#pragma once
#include <psp2kern/io/devctl.h>
/* Separate from the layout so changing rear input never rewrites tile order. */
#define REAR_PREF "ur0:data/VitaShade.rear"
static bool rear_preference(bool write,bool off) {
    uint8_t byte=off?1:0;
    int fd=ksceIoOpen(REAR_PREF,write?SCE_O_CREAT|SCE_O_WRONLY:SCE_O_RDONLY,0666);
    if(fd<0) return false;
    bool ok=write?ksceIoWrite(fd,&byte,1)==1:ksceIoRead(fd,&byte,1)==1 && byte==1;
    return ksceIoClose(fd)>=0 && ok;
}
#define PREFS "ur0:data/VitaShade.layout"
#define LEGACY_PREFS "ur0:data/VitaShade.prefs"
static void load_preferences(Shade *s) {
    int fd=ksceIoOpen(LEGACY_PREFS,SCE_O_RDONLY,0);
    Preferences *p=&s->previous;
    if(fd>=0) {
        if(ksceIoRead(fd,p,sizeof *p)==sizeof *p && p->version==1 && valid_prefs(p)) {
            s->v.has_legacy=true;
            s->v.prefs.accent=p->accent;
            s->v.prefs.shape=p->shape;
        }
        ksceIoClose(fd);
    }
    fd=ksceIoOpen(PREFS,SCE_O_RDONLY,0);
    if(fd>=0) {
        Preferences layout;
        if(ksceIoRead(fd,&layout,sizeof layout)==sizeof layout &&
           layout.version==2 && valid_prefs(&layout)) {
            layout.reserved=0;
            s->v.prefs=layout;
        }
        ksceIoClose(fd);
    }
}
static bool save_preferences(const View *v) {
    if(!valid_prefs(&v->prefs) || v->prefs.version!=2) return false;
    int fd=ksceIoOpen(PREFS,SCE_O_CREAT|SCE_O_WRONLY,0666);
    if(fd<0) return false;
    bool ok=ksceIoWrite(fd,&v->prefs,sizeof v->prefs)==sizeof v->prefs;
    return ksceIoClose(fd)>=0 && ok;
}
static atomic_int network_command,network_state,ssh_port,network_error;
static atomic_uint ip_address;
/* The single service thread sends its next report after set_radio completes. */
static atomic_int wifi_ack;
enum { WIFI_IDLE, WIFI_SENT, WIFI_REPORTED };
/* One shell worker produces a list. The UI worker consumes it without waiting
 * for network I/O. A late answer cannot replace the next menu's results. */
static atomic_uint wifi_job,wifi_expected,wifi_ready;
static WifiList wifi_reply;
static atomic_flag wifi_busy=ATOMIC_FLAG_INIT;
int shadeWifi(unsigned ticket,const WifiList *result) {
    unsigned flags;
    ENTER_SYSCALL(flags);
    SceUID pid=ksceKernelSysrootGetShellPid();
    int rc=-1;
    if(pid>0 && pid==ksceKernelGetProcessId() && ticket && ticket==atomic_load(&wifi_expected)) {
        if(!result) rc=0;
        else if(!atomic_flag_test_and_set(&wifi_busy)) {
            if(ksceKernelCopyFromUser(&wifi_reply,result,sizeof wifi_reply)>=0 &&
               (unsigned)wifi_reply.count<=WIFI_RESULTS && ticket==atomic_load(&wifi_expected)) {
                atomic_store(&wifi_ready,ticket);
                rc=0;
            }
            atomic_flag_clear(&wifi_busy);
        }
    }
    EXIT_SYSCALL(flags);
    return rc;
}
static void poll_wifi(Shade *s,unsigned now) {
    static unsigned start,serial,ticket;
    if(s->v.detail!=WIFI_LIST || !s->v.reveal || s->mode==CLOSING ||
       !wifi_is_on(&s->v)) {
        if(ticket) { atomic_store(&wifi_expected,0); atomic_store(&wifi_job,0); ticket=0; }
        s->wifi_request=0;
        if(s->v.networks.status) {
            memset(&s->v.networks,0,sizeof s->v.networks);
            memset(&s->nearby,0,sizeof s->nearby);
        }
        return;
    }
    if(s->wifi_request) {
        if(++serial>0x7ffff) serial=1;
        ticket=serial;
        start=now;
        atomic_store(&wifi_ready,0);
        atomic_store(&wifi_expected,ticket);
        atomic_store(&wifi_job,(ticket<<12)|(s->wifi_request<0?0:s->wifi_request<<7));
        s->wifi_request=0;
    }
    if(!ticket) return;
    if(atomic_load(&wifi_ready)==ticket && !atomic_flag_test_and_set(&wifi_busy)) {
        update_networks(s,&wifi_reply);
        memset(&wifi_reply,0,sizeof wifi_reply);
        atomic_flag_clear(&wifi_busy);
    } else if(now-start>14000) {
        s->v.networks=(WifiPage){.status=NET_TIMEOUT};
    } else return;
    atomic_store(&wifi_expected,0);
    atomic_store(&wifi_job,0);
    ticket=0;
}
/* Queue only while Music is visible. A ticket expires on close, on timeout
 * or when a transport action supersedes a status read. */
static atomic_uint music_job,music_expected,music_ready;
static atomic_flag music_busy=ATOMIC_FLAG_INIT;
static MusicInfo music_reply;
int shadeMusic(unsigned ticket,const MusicInfo *info) {
    unsigned saved;
    ENTER_SYSCALL(saved);
    int rc=-1;
    SceUID pid=ksceKernelSysrootGetShellPid();
    if(pid>0 && pid==ksceKernelGetProcessId() && ticket && ticket==atomic_load(&music_expected)) {
        if(!info) rc=0;
        else if(!atomic_flag_test_and_set(&music_busy)) {
            if(ksceKernelCopyFromUser(&music_reply,info,sizeof music_reply)>=0 &&
               music_reply.state<=MUSIC_UNAVAILABLE && ticket==atomic_load(&music_expected)) {
                music_reply.title[sizeof music_reply.title-1]=0;
                music_reply.artist[sizeof music_reply.artist-1]=0;
                atomic_store(&music_ready,ticket);
                rc=0;
            }
            atomic_flag_clear(&music_busy);
        }
    }
    EXIT_SYSCALL(saved);
    return rc;
}
static void poll_music(Shade *s,unsigned now) {
    static unsigned serial,ticket,start;
    MusicInfo *m=&s->v.music;
    if(s->v.detail!=MUSIC || !s->v.reveal || s->mode==CLOSING) {
        if(ticket) {
            atomic_store(&music_expected,0);
            atomic_store(&music_job,0);
            ticket=0;
        }
        if(m->state) memset(m,0,sizeof *m);
        s->music_request=0;
        return;
    }
    if(ticket && atomic_load(&music_ready)==ticket && !atomic_flag_test_and_set(&music_busy)) {
        *m=music_reply;
        memset(&music_reply,0,sizeof music_reply);
        atomic_flag_clear(&music_busy);
        atomic_store(&music_expected,0);
        ticket=0;
    }
    if(ticket && now-start>=1600) {
        *m=(MusicInfo){.state=MUSIC_UNAVAILABLE};
        s->music_request=0;
    } else if(!s->music_request && (ticket || (m->state && now-start<500))) return;
    if(++serial>0x7ffff) serial=1;
    ticket=serial;
    start=now;
    atomic_store(&music_ready,0);
    atomic_store(&music_expected,ticket);
    atomic_store(&music_job,(ticket<<12)|(s->music_request?s->music_request:READ_PLAYER));
    s->music_request=0;
}
int shadeServices(unsigned ip,int services,int port,int failed) {
    unsigned saved;
    ENTER_SYSCALL(saved);
    int reply=-1;
    SceUID shell=ksceKernelSysrootGetShellPid();
    if(shell>0 && shell==ksceKernelGetProcessId() && (unsigned)services<=10 &&
       (unsigned)port<=65535 && (unsigned)failed<=OPEN_MUSIC) {
        atomic_store(&ip_address,ip);
        atomic_store(&network_state,services);
        atomic_store(&ssh_port,port);
        if(failed) atomic_store(&network_error,failed);
        int cmd=atomic_exchange(&network_command,0);
        if(cmd==WIFI_ON || cmd==WIFI_OFF) atomic_store(&wifi_ack,WIFI_SENT);
        else if(atomic_load(&wifi_ack)==WIFI_SENT) atomic_store(&wifi_ack,WIFI_REPORTED);
        reply=cmd|(atomic_load(&visible)?POLL:0);
        if(reply==POLL) reply|=atomic_exchange(&wifi_job,0);
        if(reply==POLL) reply|=atomic_exchange(&music_job,0);
    }
    EXIT_SYSCALL(saved);
    return reply;
}
static SceBtRegisteredInfo paired[16];
static void devices(View *v,bool action) {
    if(v->bluetooth!=1 || v->flight) { v->bt_count=0; return; }
    if(!action) {
        v->bt_count=limit(ksceBtGetRegisteredInfo(0,0,paired,sizeof paired),0,16);
        if(v->bt_index>=v->bt_count) v->bt_index=0;
    }
    if(!v->bt_count || v->bt_index>=v->bt_count) return;
    SceBtRegisteredInfo *d=paired+v->bt_index;
    unsigned char *m=d->mac;
    unsigned a=m[0]|(m[1]<<8)|(m[2]<<16)|((unsigned)m[3]<<24),b=m[4]|(m[5]<<8);
    memcpy(v->device,d->name,sizeof v->device-1);
    v->device[sizeof v->device-1]=0;
    v->bt_state=ksceBtGetConnectingInfo(a,b);
    if(action) {
        int rc=v->bt_state==5?ksceBtStartDisconnect(a,b):ksceBtStartConnect(a,b);
        if(rc<0) v->radio_error=DEVICES;
    }
}
/* These ES4 exports take two clock values. Use only matched pairs so
 * a clock that the picker cannot round-trip stays under external control. */
extern int kscePowerGetGpuClockFrequencyInternal(int *a,int *b);
extern int kscePowerSetGpuClockFrequencyInternal(int a,int b);
static int read_clock(int i) {
    switch(i) {
    case CPU_CLOCK: return kscePowerGetArmClockFrequency();
    case GPU_CLOCK: {
        int a=0,b=0;
        if(kscePowerGetGpuClockFrequencyInternal(&a,&b)<0 || a!=b || a<=0) return -1;
        return a;
    }
    case BUS_CLOCK: return kscePowerGetBusClockFrequency();
    case XBAR_CLOCK: return kscePowerGetGpuXbarClockFrequency();
    }
    return -1;
}
static int write_clock(int i,int mhz) {
    switch(i) {
    case CPU_CLOCK: return kscePowerSetArmClockFrequency(mhz);
    case GPU_CLOCK: return kscePowerSetGpuClockFrequencyInternal(mhz,mhz);
    case BUS_CLOCK: return kscePowerSetBusClockFrequency(mhz);
    case XBAR_CLOCK: return kscePowerSetGpuXbarClockFrequency(mhz);
    }
    return -1;
}
#include "clocks.h"
static void details(View *v) {
    if(v->detail==DEVICES) devices(v,false);
    if(v->detail==STORAGE) {
        static const char *const drives[]={"ux0:","ur0:","uma0:","imc0:"};
        for(int i=0;i<4;i++) {
            SceIoDevInfo info={0};
            v->free_mb[i]=ksceIoDevctl(drives[i],0x3001,NULL,0,&info,sizeof info)<0?-1:(int)(info.free_size>>20);
        }
    }
    if(v->detail==BATTERY) {
        v->health=kscePowerGetBatterySOH();
        v->cycles=kscePowerGetBatteryCycleCount();
        v->capacity=kscePowerGetBatteryFullCapacity();
        int t=kscePowerGetBatteryTemp();
        v->temp=t<0?-1:t/100;
        v->voltage=kscePowerGetBatteryVolt();
    }
    if(v->detail==PROFILE || v->detail==TUNE) read_clocks(v);
}
/* Count only successful socket byte totals. No packet data or endpoints are read. */
static atomic_uint received,sent;
static int count_bytes(int result,atomic_uint *total) {
    if(result>0) atomic_fetch_add_explicit(total,(unsigned)result,memory_order_relaxed);
    return result;
}
static int rx_hook(void *p) { return count_bytes(TAI_CONTINUE(int,ref[RX],p),&received); }
static int tx_hook(void *p) { return count_bytes(TAI_CONTINUE(int,ref[TX],p),&sent); }
static int rxm_hook(int fd,void *p,int f) { return count_bytes(TAI_CONTINUE(int,ref[RXM],fd,p,f),&received); }
static int txm_hook(int fd,void *p,int f) { return count_bytes(TAI_CONTINUE(int,ref[TXM],fd,p,f),&sent); }
static void counters(void) {
    const unsigned ids[]={0x144C9758,0x39796C01,0x32C1AE45,0xAEC6BE5D};
    const void *fn[]={rx_hook,tx_hook,rxm_hook,txm_hook};
    for(int i=0;i<4;i++)
        hooks[RX+i]=taiHookFunctionExportForKernel(KERNEL_PID,&ref[RX+i],"SceNetPs",0x2CBED2C6,ids[i],fn[i]);
}
