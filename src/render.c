#include "shade.h"
#include "art.h"
#ifdef __VITA_KERNEL__
#include <psp2kern/kernel/sysclib.h>
#else
#include <string.h>
#endif
#define RGB(hex) (0xff000000u | ((hex & 255u)<<16) | (hex & 0xff00u) | (hex>>16))
#define WHITE RGB(0xf4f6ff)
#define SOFT RGB(0xb4bed2)
#define MINT RGB(0x82ecd1)
#define BLUE RGB(0xa6c8ff)
#define INK RGB(0x102f30)
#define BASE RGB(0x121823)
#define CARD RGB(0x293344)
typedef struct { uint32_t *p; int y; } Row;
typedef const unsigned char *Mask;
static void bar(Row r,int x,int w,uint32_t color) {
    int end=limit(x+w,0,WIDTH);
    for(int i=x<0?0:x;i<end;i++) r.p[i]=color;
}
static void pill(Row r,int x,int y,int w,int h,int radius,uint32_t color) {
    int dy=r.y-y;
    if(dy<0 || dy>=h) return;
    if(dy>=h/2) dy=h-1-dy;
    int dx=0;
    if(dy<radius) {
        int a=radius*2-1-2*dy,b=radius*2-1;
        while(b*b+a*a>4*radius*radius) { ++dx; b-=2; }
    }
    bar(r,x+dx,w-2*dx,color);
}
static void mask(Row r,int x,int y,Mask m,uint32_t color) {
    int row=r.y-y;
    if(row<0 || row>=m[1]) return;
    for(int i=x<0?-x:0;i<m[0] && x+i<WIDTH;i++) {
        int n=row*m[0]+i, a=m[2+n/2];
        a=n%2?a&15:a>>4;
        if(a==0) continue;
        if(a==15) { r.p[x+i]=color; continue; }
        uint32_t bg=r.p[x+i],b=16-a;
        uint32_t rb=(((bg&0xff00ff)*b+(color&0xff00ff)*a)>>4)&0xff00ff;
        uint32_t g=(((bg&0xff00)*b+(color&0xff00)*a)>>4)&0xff00;
        r.p[x+i]=0xff000000|rb|g;
    }
}
static void value(Row r,int x,int y,int n,bool pct) {
    if(n<0) { mask(r,x-12,y,digits[12],SOFT); return; }
    if(pct) { x-=19; mask(r,x,y,digits[11],WHITE); }
    do { x-=12; mask(r,x,y,digits[n%10],WHITE); n/=10; } while(n);
}
static const uint32_t palette[]={MINT, BLUE, RGB(0xffbc95), RGB(0xd9baff), RGB(0xffadc5)};
static int label(Row r,int x,int y,const char *str,uint32_t color) {
    if(r.y<y || r.y>=y+23) return x;
    for(;*str;str++) {
        unsigned n=(unsigned char)*str;
        Mask g=glyphs[(n<32 || n>126?'?':n)-32];
        mask(r,x,y,g,color);
        x+=g[0];
    }
    return x;
}
static int number(Row r,int x,int y,int n,const char *unit,uint32_t color) {
    if(r.y<y || r.y>=y+23) return x;
    if(n<0) return label(r,x,y,"--",color);
    char buf[12], *end=buf+11;
    *end=0;
    do { *--end='0'+n%10; n/=10; } while(n);
    return label(r,label(r,x,y,end,color),y,unit,color);
}
/* Submenus use a separate 24 px atlas so text stays sharp. */
static Mask big_glyph(unsigned char c) { return large[(c<32 || c>126?'?':c)-32]; }
static int measure_text(const char *str) {
    int w=0;
    for(;*str;str++) w+=big_glyph((unsigned char)*str)[0];
    return w;
}
static int text(Row r,int x,int y,const char *str,uint32_t color) {
    if(r.y<y || r.y>=y+31) return x;
    for(;*str;str++) {
        Mask glyph=big_glyph((unsigned char)*str);
        mask(r,x,y,glyph,color);
        x+=glyph[0];
    }
    return x;
}
static void center(Row r,int x,int y,const char *str,uint32_t color) {
    if(r.y>=y && r.y<y+31) text(r,x-measure_text(str)/2,y,str,color);
}
static int reading(Row r,int x,int y,int n,const char *unit,uint32_t color) {
    if(r.y<y || r.y>=y+31) return x;
    if(n<0) return text(r,x,y,"--",color);
    char buf[12],*p=buf+11;
    *p=0;
    do { *--p='0'+n%10; n/=10; } while(n);
    return text(r,text(r,x,y,p,color),y,unit,color);
}
static void address(Row r,const View *v,int x,int y,int port) {
    if(!v->ip) { text(r,x,y,"No IP address",SOFT); return; }
    for(int k=0;k<4;k++) x=reading(r,x,y,(v->ip>>(8*k))&255,k<3?".":"",WHITE);
    if(port>0) reading(r,text(r,x,y,":",SOFT),y,port,"",WHITE);
}
static void header(Row r,const View *v) {
    uint32_t a=palette[v->prefs.accent];
    if(v->detail==EDIT) text(r,39,22,"<  Cancel",a);
    else if(v->detail) text(r,39,22,"<  Back to tiles",a);
    else {
        mask(r,36,20,title,WHITE);
        pill(r,218,14,87,49,24,v->pressed==STYLE?RGB(0x43536a):CARD);
        pill(r,310,14,87,49,24,v->pressed==EDIT?RGB(0x43536a):CARD);
        center(r,261,22,"Style",a);
        center(r,353,22,"Edit",a);
    }
    if(v->rx>=0 || v->tx>=0) {
        number(r,label(r,408,13,"Down  ",SOFT),13,v->rx," KB/s",WHITE);
        number(r,label(r,408,36,"Up       ",SOFT),36,v->tx," KB/s",WHITE);
    }
    if(v->minutes>=0) {
        int h=clock_hour(v->minutes),m=v->minutes%60;
        if(h>=10) mask(r,581,23,digits[1],WHITE);
        mask(r,593,23,digits[h%10],WHITE);
        mask(r,606,23,digits[10],SOFT); mask(r,614,23,digits[m/10],WHITE);
        mask(r,626,23,digits[m%10],WHITE);
        label(r,644,27,clock_pm(v->minutes)?"PM":"AM",SOFT);
    }
    pill(r,700,20,32,17,4,SOFT);
    pill(r,702,22,28,13,2,BASE);
    pill(r,733,25,3,7,1,SOFT);
    if(v->battery>0) pill(r,704,24,limit(v->battery*24/100,2,24),9,1,
                          v->charging?a:v->battery<=15?RGB(0xff987c):WHITE);
    value(r,805,12,v->battery,true);
    if(v->charging) label(r,704,39,"Charging",a);
    else if(v->remaining>0) number(r,number(r,700,39,v->remaining/60,"h ",SOFT),39,v->remaining%60,"m left",SOFT);
    pill(r,871,13,52,52,26,v->pressed==CLOSE?RGB(0x455269):CARD);
    mask(r,879,21,i_close,WHITE);
}
static Mask const names[]={0,t_Sound,t_Dim,t_Keep,t_extra0,t_Airplane,t_Bluetooth,t_Reboot,
    t_Power,t_extra1,t_extra2,t_extra3,t_extra4,t_extra5,t_extra6,t_extra7,t_extra8,t_extra9,t_extra10,t_Sleep,t_extra11};
static Mask const icons[]={0,i_volume,i_dim,i_awake,i_wifi,i_plane,i_bluetooth,i_reboot,i_off,
    i_net,i_phones,i_ftp,i_ssh,i_cpu,i_fps,i_shot,i_touch,i_battery,i_storage,i_sleep,i_settings};
static const char *const profiles[]={"System","Saver","Balanced","Performance","Custom"};
static const char *state(int n) { return n<0?"Unavailable":n?"On":"Off"; }
static void tile(Row r,const View *v,int at,int x,int y,int h) {
    if(x+TILE_W<=0 || x>=WIDTH || r.y<y || r.y>=y+h) return;
    bool editing=v->detail==EDIT;
    int id=editing?v->draft[at]:v->prefs.order[at],on=0;
    const char *sub="";
    static const char *const timer[]={"Off","5 min","15 min","30 min","1 hour","2 hours"};
    switch(id) {
    case SOUND:
        on=v->volume>0 && !v->audio_offline;
        sub=v->audio_offline?"Offline":v->volume==0?"Muted":state(v->volume);
        break;
    case DIM: on=v->dim; sub=state(on); break;
    case AWAKE: on=v->timer; sub=timer[on]; break;
    case WIFI: case BLUETOOTH: {
        int n=id==WIFI?v->wifi:v->bluetooth;
        on=n==1 && !v->flight; sub=v->flight==1?"Airplane on":state(n); break;
    }
    case FLIGHT: on=v->flight==1; sub=state(v->flight); break;
    case REBOOT: sub="Restart"; break;
    case OFF: sub="Shut down"; break;
    case NETWORK: sub=v->ip?"IP address":"Offline"; break;
    case DEVICES: sub="Paired list"; break;
    case FTP: case SSH: { int n=id==FTP?v->ftp:v->ssh; on=n==1; sub=state(n); break; }
    case PROFILE: on=v->profile; sub=profiles[on]; break;
    case FPS: on=v->fps_on; sub=on?"On / hold stats":"Hold for stats"; break;
    case SHOT: sub=v->shot<0?"Save failed":v->shot?"Saved":"Capture"; break;
    case TOUCHPAD: on=v->rear_locked; sub=on?"Rear locked":"Rear enabled"; break;
    case BATTERY: sub="Health"; break;
    case STORAGE: sub="Free space"; break;
    case SLEEP: sub="Standby"; break;
    case SETTINGS: sub="Hold for shell"; break;
    }
    bool power=id==REBOOT || id==OFF, armed=v->confirm==id;
    if(editing) {
        on=v->picked==at;
        sub=on?"Selected":v->picked<0?"Select":"Swap here";
        armed=false;
    } else if(armed) { sub=power?(v->progress==100?"Release":"Hold to confirm"):"Tap again"; on=1; }
    else if(v->radio_error==id) sub="Try again";
    uint32_t accent=palette[v->prefs.accent];
    uint32_t bg=armed?RGB(0xffb899):on?accent:CARD;
    if(!editing && id==v->pressed && !armed) bg=on?RGB(0xe3edff):RGB(0x43536a);
    int rad=v->prefs.shape==1?7:v->prefs.shape==2?h/2:23;
    pill(r,x,y,TILE_W,h,rad,bg);
    uint32_t fg=on?INK:WHITE;
    int mid=y+h/2;
    mask(r,x+16,mid-18,id==SOUND && !v->volume?i_mute:icons[id],on?INK:power?RGB(0xffb899):accent);
    mask(r,x+63,mid-26,names[id],fg);
    label(r,x+64,mid+2,sub,on?RGB(0x24354a):SOFT);
    if(armed && power) {
        pill(r,x+25,mid+26,163,4,2,RGB(0xcd866a));
        if(v->progress>2) pill(r,x+25,mid+26,163*v->progress/100,4,2,INK);
    }
}
static void slider(Row r,const View *v,bool audio) {
    int y=audio?AUDIO_Y:LIGHT_Y, n=audio?v->volume:v->light;
    uint32_t accent=audio?(v->audio_offline?SOFT:BLUE):palette[v->prefs.accent];
    mask(r,38,y-18,audio?(n?i_volume:i_mute):i_sun,accent);
    mask(r,90,y-15,audio?t_Volume:t_Brightness,WHITE);
    int x=SLIDER_X+(SLIDER_END-SLIDER_X)*limit(n,0,100)/(audio?30:100);
    pill(r,SLIDER_X-10,y-10,SLIDER_END-SLIDER_X+20,20,10,CARD);
    if(n>=0) {
        pill(r,SLIDER_X-10,y-10,x-SLIDER_X+20,20,10,accent);
        int d=v->pressed==(audio?AUDIO:LIGHT)?21:17;
        pill(r,x-d,y-d,2*d,2*d,d,WHITE);
        pill(r,x-7,y-7,14,14,7,accent);
    }
    if(audio && v->ceiling==21) {
        int cap=SLIDER_X+(SLIDER_END-SLIDER_X)*7/10;
        pill(r,cap-1,y-11,3,22,1,BASE);
        mask(r,cap+17,y-12,s_limit,SOFT);
    }
    value(r,921,y-15,n,!audio);
}
static void button(Row r,const View *v,int col,int y,int h,int target,const char *str,bool active) {
    if(r.y<y || r.y>=y+h) return;
    int x=TILE_X+col*TILE_STEP;
    uint32_t bg=active?palette[v->prefs.accent]:CARD;
    if(v->pressed==target) bg=active?WHITE:RGB(0x43536a);
    pill(r,x,y,TILE_W,h,21,bg);
    center(r,x+TILE_W/2,y+(h-31)/2,str,active?INK:WHITE);
}
static void metric(Row r,int i,const char *name,int n,const char *unit,uint32_t color) {
    int x=38+225*i;
    text(r,x,122,name,SOFT);
    reading(r,x,162,n,unit,color);
}
static void clock_cards(Row r,const View *v) {
    static const char *const names[]={"CPU","GPU","Bus","XBAR"};
    if(r.y<119 || r.y>=205) return;
    for(int i=0;i<4;i++) {
        int x=TILE_X+i*TILE_STEP;
        bool selected=v->detail==TUNE && i==v->domain;
        uint32_t bg=v->pressed==CLOCK_CPU+i?RGB(0x43536a):RGB(0x202a39);
        if(selected) pill(r,x,119,213,86,20,palette[v->prefs.accent]);
        pill(r,x+2,121,209,82,18,bg);
        text(r,x+18,128,names[i],selected?palette[v->prefs.accent]:SOFT);
        reading(r,x+18,163,v->clocks[i]," MHz",WHITE);
    }
}
static void detail(Row r,const View *v) {
    int id=v->detail;
    const char *buttons[4]={0,0,0,"Back"};
    uint32_t a=palette[v->prefs.accent];
    int selected=-1;
    static Mask const titles[STATS+1]={
        [SETTINGS]=h_settings,[PROFILE]=h_clock,[STATS]=h_stats,[TUNE]=h_tune,
        [NETWORK]=h_network,[STYLE]=h_style,[TOUCHPAD]=h_touch,[BATTERY]=h_battery,
        [DEVICES]=h_devices,[SSH]=h_ssh,[FTP]=h_ftp,[STORAGE]=h_storage
    };
    if((unsigned)id<=STATS && titles[id]) mask(r,36,77,titles[id],a);
    if(v->radio_error==id || (id==NETWORK && v->radio_error==WIFI)) text(r,310,80,"Request failed",RGB(0xffb899));
    switch(id) {
    case SETTINGS:
        text(r,38,122,"Save your progress before requesting a LiveArea restart.",WHITE);
        text(r,38,165,"This works from LiveArea on supported systems.",SOFT);
        buttons[0]=v->confirm==FIRST?"Tap to confirm":"Restart shell";
        break;
    case STYLE:
        text(r,38,140,"Tap a style option to cycle through its choices.",WHITE);
        buttons[0]="Accent color"; buttons[1]=v->prefs.shape==1?"Square":v->prefs.shape?"Pill":"Rounded";
        buttons[2]=v->prefs.opacity==1?"85% opaque":v->prefs.opacity?"70% opaque":"Opaque";
        buttons[3]="Reset style"; selected=0; break;
    case NETWORK: case FTP: case SSH: {
        bool net=id==NETWORK;
        int n=net?v->wifi:id==SSH?v->ssh:v->ftp;
        address(r,v,39,122,net?0:id==SSH?v->port:1337);
        text(r,39,165,net?"Switching off Wi-Fi disconnects network sessions.":id==SSH?
             "Stopping SSH disconnects active sessions.":"FTP is unencrypted. Finish transfers before stopping.",SOFT);
        if(n>=0) buttons[0]=v->confirm==FIRST?"Tap to confirm":net?(n?"Wi-Fi off":"Wi-Fi on"):n?"Stop server":"Start server";
        else text(r,39,245,"Service unavailable",SOFT);
        break;
    }
    case DEVICES:
        if(v->bluetooth!=1 || v->flight) text(r,38,140,"Turn on Bluetooth first.",WHITE);
        else if(!v->bt_count) text(r,38,140,"No paired devices found.",WHITE);
        else {
            text(r,38,122,v->device,WHITE);
            int x=reading(r,reading(r,38,165,v->bt_index+1," of ",SOFT),165,v->bt_count,"    ",SOFT);
            text(r,x,165,v->bt_state==5?"Connected":v->bt_state==2?"Connecting":"Paired",a);
            buttons[0]="Previous"; buttons[1]="Next"; buttons[2]=v->bt_state==5?"Disconnect":"Connect";
        }
        break;
    case PROFILE: case TUNE: {
        bool tuning=id==TUNE;
        const char *status="Tap a clock to tune it.";
        uint32_t color=SOFT;
        if(v->clock_status==CLOCK_REJECTED) { status="Request rejected or overridden"; color=RGB(0xffb899); }
        else if(v->clock_status==CLOCK_CHANGED) { status="Another app changed the clock"; color=RGB(0xffb899); }
        else if(v->clock_status==CLOCK_OK) { status="Applied"; color=a; }
        else if(v->clock_status==CLOCK_RESTORED) { status=tuning?"Clock reset":"All clocks reset"; color=a; }
        text(r,311,79,status,color);
        clock_cards(r,v);
        button(r,v,3,PROFILE_BACK_Y,PROFILE_BACK_H,tuning?RETURN_PROFILE:BACK,"<  Back",true);
        if(tuning) {
            buttons[0]="-   Lower"; buttons[2]="+   Higher";
            buttons[3]=v->confirm==FOURTH?"Confirm":"Apply";
            if(v->pending_mhz>0) selected=3;
            reading(r,313,247,v->pending_mhz," MHz",a);
            bool boost=v->domain==CPU_CLOCK && v->pending_mhz==500;
            button(r,v,0,310,50,RESET_CLOCK,"Reset to default",false);
            text(r,269,318,boost?"500 MHz may increase heat.":
                 v->domain==CPU_CLOCK && !v->allow_500?"500 MHz requires LOLIcon.":"Apply changes this clock only.",
                 boost?RGB(0xffb899):SOFT);
        } else {
            static const char *const preset[]={"Reset to default","Saver","Balanced","Performance"};
            static const char *const freq[]={"All clocks","222 MHz","333 MHz","444 MHz"};
            for(int i=0;i<4;i++) {
                int x=36+225*i;
                bool active=i==v->profile;
                pill(r,x,225,213,77,21,v->pressed==FIRST+i?RGB(0x43536a):active?a:CARD);
                bool dark=active && v->pressed!=FIRST+i;
                center(r,x+106,231,preset[i],dark?INK:WHITE);
                center(r,x+106,263,freq[i],dark?INK:SOFT);
            }
            button(r,v,0,310,50,TUNE,"Tune clocks",false);
            button(r,v,1,310,50,STATS,"FPS stats",false);
            return;
        }
        break;
    }
    case STATS:
        text(r,250,79,v->fps_on?"Close the panel to collect samples.":"Enable to start a new session.",SOFT);
        metric(r,0,"Last",v->samples?v->fps:-1," FPS",WHITE);
        metric(r,1,"Average",v->samples?v->fps_mean:-1," FPS",a);
        metric(r,2,"Low",v->samples?v->fps_min:-1," FPS",WHITE);
        metric(r,3,"High",v->samples?v->fps_max:-1," FPS",WHITE);
        buttons[0]=v->fps_on?"Disable":"Enable"; buttons[1]="Reset stats";
        reading(r,38,318,v->samples," one-second samples",SOFT);
        break;
    case TOUCHPAD:
        text(r,38,122,"Pause the rear touchpad for five minutes.",WHITE);
        if(v->rear_locked) reading(r,38,165,v->seconds," seconds left",a);
        else text(r,38,165,"The touchscreen stays enabled.",SOFT);
        buttons[0]="Rear enabled"; buttons[1]="Lock rear"; selected=v->rear_locked; break;
    case BATTERY:
        metric(r,0,"Health",v->health,"%",a);
        metric(r,1,"Cycles",v->cycles,"",WHITE);
        metric(r,2,"Capacity",v->capacity," mAh",WHITE);
        metric(r,3,"Voltage",v->voltage," mV",WHITE);
        reading(r,text(r,38,246,"Battery temperature    ",SOFT),246,v->temp," C",WHITE);
        break;
    case STORAGE: {
        static const char *const drive[]={"ux0","ur0","uma0","imc0"};
        for(int k=0;k<4;k++) {
            int n=v->free_mb[k];
            metric(r,k,drive[k],n>=102400?n/1024:n,n>=102400?" GiB free":" MiB free",WHITE);
        }
        break;
    }
    }
    for(int i=0;i<4;i++) if(buttons[i])
        button(r,v,i,225,77,FIRST+i,buttons[i],i==selected);
}
void fps_row(int fps,int y,uint32_t *pixels) {
    Row r={pixels,y};
    bar(r,0,92,BASE);
    number(r,10,4,fps," FPS",MINT);
}
void render_row(const View *v,int y,uint32_t *pixels) {
    Row r={pixels,y};
    bar(r,0,WIDTH,BASE);
    if(y<TILE_Y) header(r,v);
    else if(v->detail && v->detail!=EDIT) detail(r,v);
    else if(y<TILE_Y+TILE_H) {
        int first=4*(v->offset/WIDTH);
        for(int i=first;i<first+8 && i<TILES;i++)
            tile(r,v,i,TILE_X+i%4*TILE_STEP+i/4*WIDTH-v->offset,TILE_Y,TILE_H);
    } else if(y<201) {
        for(int i=0;i<PAGES;i++) pill(r,428+24*i,180,8,8,4,CARD);
        pill(r,424+24*v->offset/WIDTH,180,16,8,4,palette[v->prefs.accent]);
    } else if(v->detail==EDIT) {
        if(v->radio_error==EDIT) text(r,38,220,"Could not save the layout. Tap Save to retry.",RGB(0xffb899));
        else if(v->picked<0) text(r,38,220,"Tap a tile, then tap another to swap. Swipe to change pages.",WHITE);
        else {
            mask(r,38,223,names[v->draft[v->picked]],palette[v->prefs.accent]);
            text(r,217,220,"Tap another tile to swap, or tap the selection to clear.",WHITE);
        }
        button(r,v,0,285,65,RESET_ORDER,"Reset order",false);
        button(r,v,2,285,65,CANCEL_ORDER,"Cancel",false);
        button(r,v,3,285,65,SAVE_ORDER,"Save",true);
    } else if(y<325) slider(r,v,y>255);
    else pill(r,432,340,96,7,3,SOFT);
}
/* Cache a full native panel, cropping it at submission time as the finger moves.
 * The FPS overlay is only visible when the panel is closed. A rate or battery
 * change affects the header alone. Tile presses dirty just the affected rows. */
static void invalidate_press(const View *v,int target,int *lo,int *hi) {
    if(!target) return;
    if(target==CLOSE) { *lo=0; if(*hi<TILE_Y) *hi=TILE_Y; return; }
    if(!v->detail && target>=SOUND && target<=TILES) {
        if(TILE_Y<*lo) *lo=TILE_Y;
        if(TILE_Y+TILE_H>*hi) *hi=TILE_Y+TILE_H;
        return;
    }
    *lo=0; *hi=PANEL;
}
int refresh_panel(PanelCache *cache,const View *v,uint32_t *canvas) {
    View *old=&cache->last;
    int height=PANEL,lo=height,hi=0;
    if(cache->valid) {
        old->fps=v->fps;
        old->reveal=v->reveal;
        if((!v->detail || v->detail==EDIT) && old->detail==v->detail) {
            if(old->offset!=v->offset) {
                old->offset=v->offset;
                lo=TILE_Y; hi=201;
            }
            if(old->light!=v->light) {
                old->light=v->light;
                if(lo>201) lo=201;
                hi=256;
            }
            /* Sound status also changes when the slider crosses mute. */
            if(old->volume>0 && v->volume>0 && old->volume!=v->volume) {
                old->volume=v->volume;
                if(lo>256) lo=256;
                hi=325;
            }
        }
        if(old->pressed!=v->pressed) {
            invalidate_press(v,old->pressed,&lo,&hi);
            invalidate_press(v,v->pressed,&lo,&hi);
            old->pressed=v->pressed;
        }
        if(old->rx!=v->rx || old->tx!=v->tx || old->minutes!=v->minutes ||
           old->remaining!=v->remaining || old->battery!=v->battery || old->charging!=v->charging) {
            old->rx=v->rx; old->tx=v->tx; old->minutes=v->minutes;
            old->remaining=v->remaining; old->battery=v->battery; old->charging=v->charging;
            lo=0;
            if(hi<TILE_Y) hi=TILE_Y;
        }
    }
    if(!cache->valid || memcmp(old,v,sizeof *v)) { lo=0; hi=height; }
    if(lo>=hi) return 0;
    for(int y=lo;y<hi;y++) render_row(v,y,canvas+y*WIDTH);
    cache->valid=true;
    *old=*v;
    return hi-lo;
}
void scaled_row(const View *v,unsigned i,unsigned w,unsigned h,uint32_t *row) {
    int y=PANEL-v->reveal+(int)(i*HEIGHT/h);
    render_row(v,y,row);
    if(w<WIDTH) {
        unsigned stride=(WIDTH<<16)/w;
        for(unsigned j=0;j<w;j++) row[j]=row[(j*stride)>>16];
    }
}
