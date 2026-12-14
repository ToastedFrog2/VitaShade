#include <vitasdkkern.h>
#include <psp2/touch.h>
#include <psp2kern/kernel/suspend.h>
#include <taihen.h>
#include <stdatomic.h>
#include "shade.h"
#include "bridge.h"
#include "audio_sync.h"
#include <psp2kern/kernel/rtc.h>

extern int ksceTouchSetSamplingState(unsigned port,SceTouchSamplingState state);
extern SceBool ksceAppMgrIsExclusiveProcessRunning(void);


enum { PEEK, READ, PEEK_REGION, READ_REGION, FRAME, RX, TX, RXM, TXM, HOOKS };
static tai_hook_ref_t ref[HOOKS];
static SceUID hooks[HOOKS],thread=-1;
static atomic_int running,block,ready,visible;
static atomic_uint frame_count,draw_count,submissions;
static atomic_int rear_lock,counter;
static atomic_int paused,notice;
#include "extras.h"
#include "capture.h"
static atomic_uint front_sample,front_seq;
static atomic_int shell_reader;
static atomic_uint shell_samples;
static void remember(unsigned count,unsigned id,unsigned x,unsigned y) {
    unsigned packed=count>1?0x80000000u:((id&255u)<<22)|((y&2047u)<<11)|(x&2047u);
    atomic_store(&front_sample,packed);
    atomic_fetch_add(&front_seq,1);
}
/* The shell helper registers its own thread so it can read the panel while
 * ordinary shell and game calls see an empty report during a captured drag. */
int shadeFront(int count,int id,int x,int y) {
    unsigned state;
    ENTER_SYSCALL(state);
    int rc=-1;
    SceUID pid=ksceKernelSysrootGetShellPid();
    if(pid>0 && pid==ksceKernelGetProcessId()) {
        atomic_store(&shell_reader,ksceKernelGetThreadId());
        if(count>0 && count<=8 && !atomic_load(&paused) && (unsigned)x<1920 && (unsigned)y<1088) {
            remember(count,id,x,y);
            atomic_fetch_add(&shell_samples,1);
        }
        rc=0;
    }
    EXIT_SYSCALL(state);
    return rc;
}
static atomic_flag painting=ATOMIC_FLAG_INIT, publishing=ATOMIC_FLAG_INIT;
static View published;
static uint32_t scanline[WIDTH];
/* Allocate only while the panel is visible. Ownership transfers under the
 * painting flag. Neither allocation nor freeing can block display submission. */
static PanelCache cache;
static SceUID canvas_id=-1;
static uint32_t *canvas;
static bool tried_canvas;
static atomic_int measure,uncached,check_idle;
static atomic_uint paint_us;
static void manage_canvas(bool show) {
    if(!show) {
        tried_canvas=false;
        if(canvas_id<0 || atomic_flag_test_and_set(&painting)) return;
        SceUID id=canvas_id;
        canvas=NULL; canvas_id=-1; cache.valid=false;
        atomic_flag_clear(&painting);
        ksceKernelFreeMemBlock(id);
    } else if(canvas_id<0 && !tried_canvas) {
        tried_canvas=true;
        SceUID id=ksceKernelAllocMemBlock("ShadePanel",SCE_KERNEL_MEMBLOCK_TYPE_KERNEL_RW,
                    (WIDTH*PANEL*4+4095)&~4095,NULL);
        if(id<0) return;
        void *ptr=NULL;
        if(ksceKernelGetMemBlockBase(id,&ptr)<0 || !ptr || atomic_flag_test_and_set(&painting)) {
            ksceKernelFreeMemBlock(id);
            return;
        }
        canvas_id=id; canvas=ptr; cache.valid=false;
        atomic_flag_clear(&painting);
    }
}
#define GUARD "ur0:data/VitaShade.pending"
#define LOG "ur0:data/VitaShade.log"
#define PREVIEW "ur0:data/VitaShade.preview"
static void report(const char *msg,int a,int b,int c) {
    char buf[144];
    int n=snprintf(buf,sizeof buf,"%s %d %d %d\n",msg,a,b,c);
    int fd=ksceIoOpen(LOG,SCE_O_WRONLY|SCE_O_CREAT|SCE_O_APPEND,0666);
    if(fd>=0) {
        if(n>0 && n<(int)sizeof buf) ksceIoWrite(fd,buf,n);
        ksceIoClose(fd);
    }
}

/* One scalar mailbox in each direction. No user pointers cross this interface. */
static atomic_int status;
static atomic_uint command;
static atomic_uint heartbeat;
int shadeExchange(int minutes,int volume,int cap) {
    unsigned state;
    ENTER_SYSCALL(state);
    int ret=-1;
    SceUID shell=ksceKernelSysrootGetShellPid();
    if(shell>0 && shell==ksceKernelGetProcessId() &&
       minutes>=-1 && minutes<1440 && volume>=-1 && volume<=30 && (cap==21 || cap==30)) {
        unsigned queued=volume>=0?atomic_exchange(&command,0):0;
        int request=queued?recent_command(queued,ksceKernelGetSystemTimeLow()):0;
        atomic_store(&status,((minutes+1)<<12)|(cap<<6)|(volume+1)|(request?PRE_WRITE:0));
        atomic_fetch_add(&heartbeat,1);
        ret=request | (atomic_load(&visible)?ACTIVE:0);
    }
    EXIT_SYSCALL(state);
    return ret;
}

static int filter(unsigned port,SceTouchData *buf,unsigned n,int got) {
    if(atomic_load_explicit(&paused,memory_order_relaxed)) return got;
    if(port<=SCE_TOUCH_PORT_BACK && got>0 && (unsigned)got<=n && n<=64 &&
       buf) {
        /* The foreground process can receive front contact data even when
         * kernel polling is empty. Keep only the most recent active sample. */
        if(atomic_load(&shell_reader)==ksceKernelGetThreadId()) return got;
        const SceTouchData *last=&buf[got-1];
        if(port==0 && (uintptr_t)buf<0x40000000u && last->reportNum && last->reportNum<=8) {
            const SceTouchReport *pt=last->report;
            if((unsigned)pt->x<1920 && (unsigned)pt->y<1088)
                remember(last->reportNum,pt->id,pt->x,pt->y);
        }
        /* Only a captured panel gesture may consume front input. */
        if(port==SCE_TOUCH_PORT_FRONT && !atomic_load(&block)) return got;
        if(port==SCE_TOUCH_PORT_BACK && !atomic_load(&rear_lock)) return got;
        for(int i=0;i<got;i++) {
            /* Driver calls normally supply kernel buffers. Use the system copy
             * service if a caller instead supplied a user address. */
            if((uintptr_t)buf<0x40000000u) buf[i].reportNum=0;
            else {
                const uint32_t zero=0;
                if(ksceKernelCopyToUser(&buf[i].reportNum,&zero,sizeof zero)<0) break;
            }
        }
    }
    return got;
}
#define TOUCH(name,index) \
    static int name(unsigned p,SceTouchData *buf,unsigned n) { \
        int got=TAI_CONTINUE(int,ref[index],p,buf,n); \
        return filter(p,buf,n,got); \
    }
#define REGION(name,index) \
    static int name(unsigned p,SceTouchData *buf,unsigned n,int region) { \
        int got=TAI_CONTINUE(int,ref[index],p,buf,n,region); \
        return filter(p,buf,n,got); \
    }
TOUCH(peek,PEEK)
TOUCH(read_touch,READ)
REGION(peek_region,PEEK_REGION)
REGION(read_region,READ_REGION)

/* Diagnostic mode is opt-in for a single boot. Two equal windows use the
 * same submitted buffers, first with the fallback and then with the cache. */
#define BENCH "ur0:data/VitaShade.benchmark"
static void benchmark(const Shade *s,unsigned now,unsigned draws) {
    static int stage;
    static unsigned since,start_draws;
    if(now>=180000 || stage>=4) {
        atomic_store(&measure,0); atomic_store(&uncached,0);
        return;
    }
    if(s->mode!=OPEN || s->v.detail || s->page) {
        stage=0; since=now;
        atomic_store(&measure,0); atomic_store(&uncached,0);
        return;
    }
    unsigned span=now-since;
    if(stage==0) atomic_store(&uncached,1);
    if(!(stage&1)) {
        if(span<350) return;
        since=now; start_draws=draws; stage++;
        atomic_store(&paint_us,0); atomic_store(&measure,1);
    } else if(span>=2200) {
        atomic_store(&measure,0);
        unsigned frames=draws-start_draws;
        report(stage==1?"direct rows, fps x100, mean us":"cached rows, fps x100, mean us",
               s->v.reveal,(int)(frames*100000/span),frames?atomic_load(&paint_us)/frames:0);
        atomic_store(&uncached,0);
        stage++; since=now;
    }
}
static void publish(const View *v) {
    if(!v->reveal && !v->fps_on && !atomic_load(&visible) && !atomic_load(&counter)) return;
    if(atomic_flag_test_and_set(&publishing)) return;
    published=*v;
    atomic_store(&counter,v->fps_on);
    atomic_store(&visible,v->reveal!=0);
    atomic_flag_clear(&publishing);
}
static void paint(const SceDisplayFrameBuf *fb,int message) {
    if(message) {
        uint32_t *base=(uint32_t *)fb->base+12*fb->pitch+(fb->width-NOTICE_W)/2;
        for(int y=0;y<NOTICE_H;y++) {
            int dx=notice_row(message>0,y,scanline);
            if(ksceKernelCopyToUser(base+y*fb->pitch+dx,scanline+dx,(NOTICE_W-2*dx)*4)<0) break;
        }
        return;
    }
    if(atomic_load(&paused)) return;
    if(atomic_flag_test_and_set(&publishing)) return;
    static View v;
    v=published;
    atomic_flag_clear(&publishing);
    if(!v.reveal) {
        if(atomic_load(&capture_state)==REQUESTED) copy_image(fb);
        else if(v.fps_on) {
            for(int i=0;i<31;i++) {
                fps_row(v.fps,i,scanline);
                if(ksceKernelCopyToUser((uint32_t *)fb->base+i*fb->pitch,scanline,92*4)<0) break;
            }
        }
        return;
    }
    unsigned w=fb->width,h=fb->height;
    unsigned rows=v.reveal*h/HEIGHT;
    uint32_t *base=fb->base;
    bool reuse=canvas && !atomic_load(&uncached);
    unsigned crop=PANEL-v.reveal;
    if(reuse) {
        refresh_panel(&cache,&v,canvas);
        if(w==WIDTH && h==HEIGHT && fb->pitch==WIDTH && rows) {
            if(ksceKernelCopyToUser(base,canvas+crop*WIDTH,rows*WIDTH*4)>=0)
                atomic_fetch_add(&draw_count,1);
            return;
        }
    }
    unsigned stride=(WIDTH<<16)/w;
    for(unsigned i=0;i<rows;i++) {
        const uint32_t *src=scanline;
        if(reuse) {
            const uint32_t *line=canvas+(crop+i*HEIGHT/h)*WIDTH;
            if(w==WIDTH) src=line;
            else for(unsigned j=0;j<w;j++) scanline[j]=line[(j*stride)>>16];
        } else scaled_row(&v,i,w,h,scanline);
        if(ksceKernelCopyToUser(base+i*fb->pitch,src,w*4)<0) return;
    }
    if(rows) atomic_fetch_add(&draw_count,1);
}
static int frame(int head,int index,const SceDisplayFrameBuf *fb,int sync) {
    int message=atomic_load_explicit(&notice,memory_order_relaxed);
    bool drawing=message || atomic_load_explicit(&visible,memory_order_relaxed) ||
        atomic_load_explicit(&counter,memory_order_relaxed) ||
        atomic_load_explicit(&capture_state,memory_order_relaxed)==REQUESTED;
    if((drawing || !atomic_load_explicit(&ready,memory_order_relaxed) ||
        atomic_load_explicit(&check_idle,memory_order_relaxed)) && fb && fb->size>=sizeof(*fb) && (uintptr_t)fb->base>=0x40000000u &&
       fb->width>=320 && fb->width<=WIDTH && fb->height>=180 && fb->height<=HEIGHT &&
       fb->pitch>=fb->width && fb->pitch<=2048 &&
       (uintptr_t)fb->base<=UINT32_MAX-fb->pitch*fb->height*4 &&
       fb->pixelformat==SCE_DISPLAY_PIXELFORMAT_A8B8G8R8 && head==ksceDisplayGetPrimaryHead()) {
        atomic_fetch_add(&frame_count,1);
        if(drawing && !(index && ksceAppMgrIsExclusiveProcessRunning()) &&
           !atomic_flag_test_and_set(&painting)) {
            atomic_fetch_add(&submissions,1);
            bool timing=atomic_load_explicit(&measure,memory_order_relaxed);
            unsigned t0=timing?ksceKernelGetSystemTimeLow():0;
            paint(fb,message);
            if(timing) atomic_fetch_add(&paint_us,ksceKernelGetSystemTimeLow()-t0);
            atomic_flag_clear(&painting);
        }
    }
    return TAI_CONTINUE(int,ref[FRAME],head,index,fb,sync);
}
static int read_switch(const char *section,const char *key) {
    int n=-1;
    if(ksceRegMgrGetKeyInt(section,key,&n)<0 || (n!=0 && n!=1)) return -1;
    return n;
}
static void read_radios(View *v) {
    v->wifi=read_switch("/CONFIG/NET","wifi_flag");
    v->flight=read_switch("/CONFIG/SYSTEM","flight_mode");
    v->bluetooth=read_switch("/CONFIG/BT","bt_enable");
    if(!wifi_is_on(v)) v->ip=0;
}
static unsigned radio_sent;
static void toggle_radio(Shade *s,unsigned now) {
    View *v=&s->v;
    int tile=s->radio;
    s->radio=NONE;
    if(v->wifi_pending) return;
    bool flight=tile==FLIGHT;
    bool wifi=tile==WIFI;
    int *current=flight?&v->flight:wifi?&v->wifi:&v->bluetooth;
    int before=*current;
    read_radios(v);
    if(before<0 || before!=*current || (!flight && v->flight!=0)) return;
    if(!flight) {
        /* Send the desired state, so delayed input cannot invert a later change. */
        int cmd=wifi?(before?WIFI_OFF:WIFI_ON):(before?BT_OFF:BT_ON);
        int empty=0;
        if(wifi) atomic_store(&wifi_ack,WIFI_IDLE);
        if(!atomic_compare_exchange_strong(&network_command,&empty,cmd)) {
            v->radio_error=tile;
            s->failed=now;
        } else {
            radio_sent=now;
            if(wifi) {
                v->wifi_pending=true;
                v->ip=0;
            }
            v->radio_error=NONE;
        }
        return;
    }
    int rc=ksceRegMgrSetKeyInt("/CONFIG/SYSTEM","flight_mode",1-before);
    read_radios(v);
    if(rc<0 || *current!=1-before) {
        v->radio_error=tile;
        s->failed=now;
    } else v->radio_error=NONE;
}
static void refresh(Shade *s) {
    read_radios(&s->v);
    read_clocks(&s->v);
    s->v.remaining=kscePowerGetBatteryLifeTime();
    s->v.battery=kscePowerGetBatteryLifePercent();
    s->v.charging=kscePowerIsBatteryCharging()>0;
    int b;
    if(ksceRegMgrGetKeyInt("/CONFIG/DISPLAY","brightness",&b)>=0 && b>=21 && b<=65536) {
        int level=limit((b*100+32768)/65536,1,100);
        if(level!=s->v.light) s->v.dim=false;
        s->v.light=level;
    }
}
static void apply(Shade *s) {
    if(s->dirty_light || s->save_light) {
        int b=s->v.light*65536/100;
        if(kscePowerSetDisplayBrightness(b)<0) refresh(s);
        else if(s->save_light) ksceRegMgrSetKeyInt("/CONFIG/DISPLAY","brightness",b);
        s->dirty_light=s->save_light=false;
    }
    if(s->dirty_volume || s->save_volume) {
        if(s->v.volume>=0 && !s->v.audio_offline)
            atomic_store(&command,audio_command(ksceKernelGetSystemTimeLow(),s->v.volume,s->save_volume));
        s->dirty_volume=s->save_volume=false;
    }
}
/* Query only on initial contact in the top-right trigger area. Treat
 * unknown owners as system UI during wake and LiveArea transitions. */
static bool app_owns_screen(void) {
    SceUID shell=ksceKernelSysrootGetShellPid();
    if(shell<=0) return false;
    SceDisplayFrameBufInfo info={0};
    info.size=sizeof info;
    if(ksceDisplayGetProcFrameBufInternal(-1,ksceDisplayGetPrimaryHead(),0,&info)<0)
        return false;
    return info.framebuf.base && info.pid>0 && info.pid!=KERNEL_PID && info.pid!=shell;
}
static Shade ui;
static int worker(SceSize len,void *arg) {
    Shade *s=&ui;
    init_shade(s);
    load_preferences(s);
    s->v.rear_locked=s->v.rear_off=rear_preference(false,false);
    Preferences saved=s->v.prefs;
    bool bench=ksceIoRemove(BENCH)>=0;
    unsigned idle_start=0,idle_frames=0;
    int last_level=-1;
    unsigned readings=0;
    bool idle_done=false;
    unsigned sample=0,shot_delay=0,stamp=0;
    int detail=0,device=-1;
    bool service_logged=false;
    unsigned last_draw=0,draws=0,beat=0,tick=0,errors=0;
    unsigned now=0, prev=ksceKernelGetSystemTimeLow(), carry=0;
    bool sampling=false, drawn=false, guarded=true, checked=false, shown=false;
    unsigned probe=0,seq=0,last_contact=0,raw=0;
    bool contact=false,logged_pull=false,logged_audio=false;
    AudioSync audio={0};
    unsigned clock_check=0,audio_checks=0,max_gap=0,open_since=0;
    int shell_minutes=-1;
    bool check_audio=false;
    int demo=0;
    unsigned gestures=0,opened=0,closed=0;
    bool was_open=false,previewing=false;
    report("VitaShade 0.5.1: display, touch, shell PID",hooks[FRAME],hooks[PEEK],ksceKernelSysrootGetShellPid());
    unsigned radio_check=0,changes=0;
    bool page_logged=false,ps_down=false,corner_logged=false;
    Shortcut shortcut={0};
    const unsigned combo=SCE_CTRL_LTRIGGER|SCE_CTRL_RTRIGGER|SCE_CTRL_SELECT;
    unsigned notice_at=0;
    while(atomic_load(&running)) {
        unsigned us=ksceKernelGetSystemTimeLow();
        unsigned elapsed=us-prev;
        carry+=elapsed; prev=us;
        if(elapsed>1000000u) { s->v.rear_locked=s->v.rear_off; s->v.seconds=0; atomic_store(&rear_lock,!shortcut.disabled && s->v.rear_off); }
        if(elapsed>1000000u && (s->v.timer || captures(s))) {
            dismiss(s); s->v.reveal=0; s->v.timer=TIMER_OFF; s->power=NONE;
        }
        now+=carry/1000; carry%=1000;
        if(now>=30000 && guarded) {
            guarded=false;
            report("guard removed, frames, touch errors",ksceIoRemove(GUARD),atomic_load(&frame_count),errors);
        }
        if(now>=12000 && !checked) {
            checked=true;
            tai_module_info_t provider;
            provider.size=sizeof provider;
            s->v.allow_500=taiGetModuleInfoForKernel(KERNEL_PID,"LOLIcon",&provider)>=0;
            read_clocks(&s->v);
            report("CPU MHz, GPU MHz, LOLIcon",s->v.clocks[0],s->v.clocks[1],s->v.allow_500);
            report("Bus MHz, XBAR MHz, profile",s->v.clocks[2],s->v.clocks[3],s->v.profile);
            read_radios(&s->v);
            counters();
            report("network counters, wifi",hooks[RX],hooks[TX],s->v.wifi);
            report("touch ready, shell polls, frames",atomic_load(&ready),atomic_load(&heartbeat),atomic_load(&frame_count));
            report("airplane, bluetooth, BT hardware",s->v.flight,s->v.bluetooth,ksceBtGetConfiguration());
        }
        /* Peek before touch sampling so the shortcut still works if the
         * touchscreen stops reporting. Leave all button reports untouched. */
        SceCtrlData pad;
        bool have_pad=ksceCtrlPeekBufferPositive(0,&pad,1)>0;
        if(have_pad && shortcut_update(&shortcut,now,(pad.buttons&combo)==combo)) {
            if(shortcut.disabled) {
                atomic_store(&paused,1);
                atomic_store(&block,0);
                atomic_store(&rear_lock,0);
                atomic_store(&visible,0);
                atomic_store(&counter,0);
                pause_shade(s);
                apply(s);
                poll_wifi(s,now);
                poll_music(s,now);
                demo=0; shot_delay=0;
                previewing=was_open=check_audio=ps_down=false;
                int pending=REQUESTED;
                atomic_compare_exchange_strong(&capture_state,&pending,FAILED);
            } else {
                /* Discard old foreground samples, including a partial pull. */
                seq=atomic_load(&front_seq);
                last_contact=now-25u;
                atomic_store(&rear_lock,s->v.rear_off);
                atomic_store(&paused,0);
            }
            notice_at=now;
            atomic_store(&notice,shortcut.disabled?-1:1);
        }
        if(atomic_load(&notice) && now-notice_at>=1100u) atomic_store(&notice,0);
        if(shortcut.disabled) {
            manage_canvas(false);
            if(atomic_load(&capture_state)!=EMPTY) finish_image(now);
            ksceKernelDelayThread(33333);
            continue;
        }
        if(!sampling) {
            if(!atomic_load(&frame_count) || ksceTouchSetSamplingState(0,SCE_TOUCH_SAMPLING_STATE_START)<0) {
                ksceKernelDelayThread(200000);
                continue;
            }
            sampling=true;
        }
        SceTouchData t;
        /* Call the next hook directly so our own touch suppression cannot hide the drag. */
        int got=TAI_CONTINUE(int,ref[PEEK],0,&t,1);
        if(got!=1 || t.reportNum>SCE_TOUCH_MAX_REPORT) {
            if(++errors>=15) {
                atomic_store(&ready,0);
                s->v.rear_locked=s->v.rear_off; s->v.seconds=0; atomic_store(&rear_lock,s->v.rear_off);
                atomic_store(&block,0);
                dismiss(s);
                s->mode=IDLE; s->v.reveal=0; s->power=NONE;
                publish(&s->v);
                manage_canvas(false);
                sampling=false;
            }
            ksceKernelDelayThread(16667);
            continue;
        }
        errors=0;
        unsigned fresh=atomic_load(&front_seq);
        if(seq!=fresh) {
            seq=fresh;
            raw=atomic_load(&front_sample);
            last_contact=now;
        }
        if(!t.reportNum && seq && now-last_contact<=24) {
            t.reportNum=(raw>>31)?2:1;
            t.report[0].id=(raw>>22)&255;
            t.report[0].x=raw&2047;
            t.report[0].y=(raw>>11)&2047;
        }
        if(!contact && t.reportNum) {
            contact=true;
            report("front touch detected, foreground samples, count",1,seq,t.reportNum);
        }
        atomic_store(&ready,1);
        /* Observe PS without changing Sony's hold interval. */
        if(captures(s)) {
            if(have_pad) {
                bool pressed=(pad.buttons&SCE_CTRL_PSBUTTON)!=0;
                if(pressed && !ps_down) { dismiss(s); s->power=NONE; }
                ps_down=pressed;
            }
        } else ps_down=false;
        unsigned current=atomic_load(&heartbeat);
        int info=0;
        if(beat!=current) {
            beat=current;
            info=atomic_load(&status);
            if(!logged_audio) {
                logged_audio=true;
                report("shell connected, volume, cap",1,(info&LEVEL)-1,(info>>6)&63);
            }
            shell_minutes=((info&~PRE_WRITE)>>12)-1;
        }
        /* Retire lost commands even while the helper is suspended. */
        unsigned queued=atomic_load(&command);
        if(queued && !recent_command(queued,ksceKernelGetSystemTimeLow())) {
            atomic_store(&command,0);
            if(audio.valid && s->target!=AUDIO) s->v.volume=audio.level;
            queued=0;
        }
        sync_audio(&audio,s,now,info,queued!=0);
        unsigned painted=atomic_load(&draw_count);
        if(painted && !shown) {
            shown=true;
            report("drawing: rows, audio level, clock minutes",s->v.reveal,s->v.volume,s->v.minutes);
        }
        /* Optional installation test. Feed only the local recognizer, never
         * inject touches into the OS. A real finger cancels this preview. */
        if(now<180000 && now-probe>=1500 && s->mode==IDLE && !t.reportNum) {
            probe=now;
            int fd=ksceIoOpen(PREVIEW,SCE_O_RDONLY,0);
            if(fd>=0) {
                ksceIoClose(fd);
                if(ksceIoRemove(PREVIEW)>=0) { demo=1; previewing=true; }
            }
        }
        if(t.reportNum) demo=0;
        if(demo) {
            t.reportNum=1; t.report[0].id=0;
            t.report[0].x=960;
            t.report[0].y=4+32*(demo-1);
            if(++demo>18) demo=0;
        }
        if(!captures(s)) {
            drawn=false;
            last_draw=now;
        } else if(draws!=painted) {
            drawn=true;
            last_draw=now;
        }
        draws=painted;
        bool previously_hidden=!s->v.reveal;
        if(captures(s) && now-last_draw>600) {
            dismiss(s); s->power=NONE; s->v.reveal=0; s->mode=t.reportNum?PASS:IDLE;
        } else if(!drawn && s->mode==OPEN && t.reportNum) {
            /* Do not activate a control before a frame has reached the display. */
            s->mode=WAIT_UP;
        } else {
            SceTouchReport *p=t.report;
            int x=t.reportNum?limit(p->x/2,0,WIDTH-1):0;
            int y=t.reportNum?limit(p->y/2,0,HEIGHT-1):0;
            bool corner=s->mode==IDLE && !s->v.reveal && t.reportNum==1 && in_system_corner(x,y);
            bool app=corner && app_owns_screen();
            step(s,now,t.reportNum,t.reportNum?p->id:0,x,y,app);
            if(corner && !corner_logged && now<180000) {
                corner_logged=true;
                report("corner: app, passed through, captured",app,s->mode==PASS,captures(s));
            }
        }
        if(!previewing && s->mode==TRACK && gestures<4) {
            if(now==s->down && ++gestures==1)
                report("edge detected, shell samples, foreground samples",1,atomic_load(&shell_samples),seq);
        }
        if(!previewing && s->mode==DRAG && !logged_pull) {
            logged_pull=true;
            report("pull recognized, frames, foreground samples",1,atomic_load(&frame_count),seq);
        }
        if(s->mode==OPEN && !was_open && opened<4) {
            ++opened;
            was_open=true;
            report(previewing?"preview, rows, volume":"swipe opened, frames painted, shell samples",
                   opened,previewing?s->v.reveal:(int)draws,previewing?s->v.volume:(int)atomic_load(&shell_samples));
        }
        if(!s->v.reveal && s->mode==IDLE) {
            if(was_open && closed<4) {
                ++closed;
                report("closed, edge contacts, foreground samples",closed,gestures,seq);
            }
            was_open=false;
            previewing=false;
        }
        atomic_store(&block,captures(s));
        if(s->save_rear) {
            if(!rear_preference(true,s->v.rear_off)) {
                s->v.rear_locked=s->v.rear_off=rear_preference(false,false);
                s->v.seconds=0;
                s->v.radio_error=TOUCHPAD;
                s->failed=now;
            }
            s->save_rear=false;
        }
        atomic_store(&rear_lock,s->v.rear_locked);
        View *v=&s->v;
        /* Only poll the RTC while drawing. Audio stalls must never blank the
         * header. Fall back to the shell on systems where RTC reads fail. */
        if(v->reveal && (previously_hidden || now-clock_check>=1000)) {
            SceDateTime t;
            if(ksceRtcGetCurrentClockLocalTime(&t)>=0 && t.hour<24 && t.minute<60)
                v->minutes=t.hour*60+t.minute;
            else if(shell_minutes>=0) v->minutes=shell_minutes;
            clock_check=now;
        }
        if(previously_hidden && v->reveal && audio_checks<3) {
            open_since=now;
            max_gap=0;
            check_audio=true;
        }
        if(check_audio) {
            unsigned gap=now-audio.last_valid;
            if(gap>max_gap) max_gap=gap;
            if(now-open_since>=6000 || !v->reveal) {
                report("panel ms, max audio gap ms, clock ready",now-open_since,max_gap,v->minutes>=0);
                audio_checks++;
                check_audio=false;
            }
        }
        if(s->save_prefs) {
            if(save_preferences(v)) saved=v->prefs;
            else {
                v->prefs=saved;
                if(v->detail!=STYLE) v->detail=EDIT;
                v->radio_error=v->detail;
                s->failed=now;
            }
            s->save_prefs=false;
        }
        if(v->reveal) s->skip_sample=true;
        if(now-sample>=1000) {
            unsigned span=now-sample;
            sample=now;
            unsigned frames=atomic_exchange(&submissions,0);
            if(span<=1500) sample_fps(s,(int)((frames*1000u+span/2)/span));
            else s->skip_sample=true;
            unsigned down=atomic_exchange(&received,0),up=atomic_exchange(&sent,0);
            if(checked && hooks[RX]>=0) v->rx=down/span;
            if(checked && hooks[TX]>=0) v->tx=up/span;
            if(v->reveal) {
                if(!v->detail) read_clocks(v);
                v->remaining=kscePowerGetBatteryLifeTime();
                v->battery=kscePowerGetBatteryLifePercent();
                v->charging=kscePowerIsBatteryCharging()>0;
            }
        }
        if(v->reveal) {
            int info=atomic_load(&network_state);
            v->ssh=(info&3)-1; v->ftp=(info>>2)-1;
            v->ip=wifi_is_on(v)?atomic_load(&ip_address):0; v->port=atomic_load(&ssh_port);
            if(info && !service_logged) {
                report("FTP module, SSH listener, IP ready",v->ftp,v->ssh,!!v->ip);
                service_logged=true;
            }
        }
        int failed=atomic_exchange(&network_error,0);
        if(failed) {
            v->radio_error=failed<=STOP_FTP?FTP:failed<=STOP_SSH?SSH:failed<=RELAUNCH?SETTINGS:
                           failed<=WIFI_OFF?WIFI:failed==OPEN_MUSIC?MUSIC:BLUETOOTH;
            s->failed=now;
        }
        if(s->action==SHOT && !v->reveal && s->mode==IDLE) {
            if(!shot_delay) shot_delay=now;
            if(now-shot_delay>=220) {
                v->shot=request_image(now);
                shot_delay=0; s->action=NONE;
            }
        } else if((s->action==MUSIC_APP || s->action==SETTINGS || s->action==SHELL) && !v->reveal) {
            if(s->action==SHELL && ksceAppMgrIsExclusiveProcessRunning()) atomic_store(&network_error,RELAUNCH);
            else atomic_store(&network_command,s->action==MUSIC_APP?OPEN_MUSIC:s->action==SETTINGS?OPEN_SETTINGS:RELAUNCH);
            s->action=NONE;
        } else if(s->action && s->action!=SHOT && s->action!=MUSIC_APP && s->action!=SETTINGS && s->action!=SHELL) {
            s->failed=now;
            if(s->action==PROFILE || s->action==TUNE) profile(v,s->action==TUNE);
            if(s->action==RESET_CLOCK) reset_selected(v);
            if(s->action==DEVICES) devices(v,true);
            if(s->action==SSH && v->ssh>=0) atomic_store(&network_command,v->ssh?STOP_SSH:START_SSH);
            if(s->action==FTP && v->ftp>=0) atomic_store(&network_command,v->ftp?STOP_FTP:START_FTP);
            s->action=NONE;
        }
        int result=finish_image(now);
        if(result) v->shot=result;
        if(v->reveal && v->detail && (detail!=v->detail || device!=v->bt_index || now-stamp>=1200)) {
            details(v);
            device=v->bt_index; stamp=now;
        }
        if(now<180000 && detail!=v->detail && (detail==PROFILE || detail==TUNE ||
           v->detail==PROFILE || v->detail==TUNE || v->detail==STATS))
            report("performance menu before, after, profile",detail,v->detail,v->profile);
        detail=v->reveal?v->detail:NONE;
        if(previously_hidden && s->v.reveal) {
            atomic_store(&notice,0);
            refresh(s);
            ps_down=have_pad && (pad.buttons&SCE_CTRL_PSBUTTON);
        }
        if(s->radio) {
            toggle_radio(s,now);
            if(changes++<4) report("airplane, bluetooth, error",s->v.flight,s->v.bluetooth,s->v.radio_error);
            radio_check=now;
        }
        /* Do not display the old IP or accept a second tap between the
         * command being picked up and the shell publishing its readback. */
        if(v->wifi_pending && atomic_load(&wifi_ack)==WIFI_REPORTED) {
            v->wifi_pending=false;
            radio_sent=0;
            read_radios(v);
            if(wifi_is_on(v)) v->ip=atomic_load(&ip_address);
            radio_check=now;
        }
        if((radio_sent || v->wifi_pending) && now-radio_sent>=1200) {
            radio_sent=0;
            int pending=atomic_load(&network_command);
            if(pending>=WIFI_ON && pending<=BT_OFF &&
               atomic_compare_exchange_strong(&network_command,&pending,0)) {
                v->radio_error=pending<=WIFI_OFF?WIFI:BLUETOOTH;
                s->failed=now;
            }
            if(v->wifi_pending) {
                v->wifi_pending=false;
                read_radios(v);
                v->radio_error=WIFI;
                s->failed=now;
                radio_check=now;
            }
        }
        if(v->reveal && !v->wifi_pending && now-radio_check>=750 && atomic_load(&network_command)<WIFI_ON) {
            read_radios(&s->v);
            radio_check=now;
        }
        int before_wifi=v->networks.status;
        poll_wifi(s,now);
        poll_music(s,now);
        if(now<180000 && v->networks.status && v->networks.status!=before_wifi)
            report("Wi-Fi result, count, connected",v->networks.status,v->networks.count,!!v->networks.connected);
        if(s->page && s->mode==OPEN && !page_logged && changes<4) {
            report("page two: airplane, bluetooth, BT hardware",s->v.flight,s->v.bluetooth,ksceBtGetConfiguration());
            page_logged=true; ++changes;
        }
        if(!s->page && changes<4) page_logged=false;
        apply(s);
        if(bench) {
            /* A single opt-in run compares LiveArea submissions while closed
             * with the open panel, and records actual helper readbacks. */
            if(!idle_done && now>=12000) {
                if(v->reveal || v->fps_on || now>=180000) {
                    idle_start=0;
                    atomic_store(&check_idle,0);
                } else if(!idle_start) {
                    idle_start=now;
                    idle_frames=atomic_load(&frame_count);
                    atomic_store(&check_idle,1);
                } else if(now-idle_start>=3000) {
                    atomic_store(&check_idle,0);
                    unsigned n=atomic_load(&frame_count)-idle_frames;
                    report("idle ms, frames, fps x100",now-idle_start,n,n*100000u/(now-idle_start));
                    idle_done=true;
                }
            }
            if(v->reveal && readings<8 && (info&LEVEL) && !(info&PRE_WRITE) &&
               audio.level!=last_level && !atomic_load(&command)) {
                last_level=audio.level;
                report("audio readback, displayed volume, clock ready",audio.level,v->volume,v->minutes>=0);
                readings++;
            }
            benchmark(s,now,draws);
            if(now>=180000) bench=false;
        }
        if(v->reveal) manage_canvas(true);
        publish(v);
        if(!v->reveal) manage_canvas(false);
        if(s->v.timer && now-tick>=1000) {
            ksceKernelPowerTick(SCE_KERNEL_POWER_TICK_DEFAULT);
            tick=now;
        }
        if(s->power && s->mode==IDLE) {
            int action=s->power;
            s->power=NONE;
            s->v.timer=TIMER_OFF;
            if(action==SLEEP) kscePowerRequestSuspend();
            else if(action==OFF || action==REBOOT) {
                if(guarded) { ksceIoRemove(GUARD); guarded=false; }
                if(action==REBOOT) kscePowerRequestColdReset();
                else kscePowerRequestStandby();
            }
        }
        ksceKernelDelayThread(s->mode==TRACK ? 8300 : 16667);
    }
    restore_clocks();
    if(sampling) ksceTouchSetSamplingState(0,SCE_TOUCH_SAMPLING_STATE_STOP);
    return 0;
}

static void cleanup(void) {
    atomic_store(&notice,0);
    atomic_store(&ready,0);
    atomic_store(&block,0);
    atomic_store(&visible,0);
    atomic_store(&counter,0); atomic_store(&rear_lock,0);
    for(int i=HOOKS-1;i>=0;i--)
        if(hooks[i]>=0) taiHookReleaseForKernel(hooks[i],ref[i]);
}
int module_start(SceSize args,const void *argp) {
    int fd=ksceIoOpen(GUARD,SCE_O_RDONLY,0);
    if(fd>=0) {
        ksceIoClose(fd);
        return SCE_KERNEL_START_FAILED;
    }
    fd=ksceIoOpen(GUARD,SCE_O_WRONLY|SCE_O_CREAT|SCE_O_TRUNC,0666);
    if(fd<0) return SCE_KERNEL_START_FAILED;
    ksceIoClose(fd);
    ksceIoRemove(LOG);
    for(int i=0;i<HOOKS;i++) hooks[i]=-1;
    const unsigned ids[]={0xBAD1960B,0x70C8AACE,0x9B3F7207,0x9A91F624};
    const void *fn[]={peek,read_touch,peek_region,read_region};
    for(int i=0;i<4;i++) {
        hooks[i]=taiHookFunctionExportForKernel(KERNEL_PID,&ref[i],"SceTouch",0xA4A7DAFC,ids[i],fn[i]);
        if(hooks[i]<0) goto fail;
    }
    hooks[FRAME]=taiHookFunctionExportForKernel(KERNEL_PID,&ref[FRAME],"SceDisplay",
                                               0x9FED47AC,0x16466675,frame);
    if(hooks[FRAME]<0) goto fail;
    thread=ksceKernelCreateThread("VitaShadeTouch",worker,0x60,0x4000,0,0x10000,NULL);
    if(thread<0) goto fail;
    atomic_store(&running,1);
    if(ksceKernelStartThread(thread,0,NULL)>=0) return SCE_KERNEL_START_SUCCESS;
    ksceKernelDeleteThread(thread);
fail:
    report("hook failure: peek, frame, thread",hooks[PEEK],hooks[FRAME],thread);
    ksceIoRemove(GUARD);
    cleanup();
    return SCE_KERNEL_START_FAILED;
}
int module_stop(SceSize args,const void *argp) {
    atomic_store(&running,0);
    if(ksceKernelWaitThreadEnd(thread,NULL,NULL)<0) return SCE_KERNEL_STOP_FAIL;
    ksceKernelDeleteThread(thread);
    ksceIoRemove(GUARD);
    cleanup();
    while(atomic_flag_test_and_set(&painting)) ksceKernelDelayThread(1000);
    release_image();
    if(canvas_id>=0) ksceKernelFreeMemBlock(canvas_id);
    atomic_flag_clear(&painting);
    return SCE_KERNEL_STOP_SUCCESS;
}
