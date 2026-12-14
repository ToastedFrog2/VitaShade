#include "shade.h"
#include "art.h"
#ifdef __VITA_KERNEL__
#include <psp2kern/kernel/sysclib.h>
#else
#include <string.h>
#endif
#define RGB(hex) (0xff000000u | ((hex & 255u)<<16) | (hex & 0xff00u) | (hex>>16))
#include "gradient.h"
#define WHITE RGB(0xf8fbff)
#define SOFT RGB(0xd1def3)
#define MINT RGB(0x82ecd1)
#define BASE RGB(0x121823)
#define VIOLET RGB(0x8065fa)
#define GREEN RGB(0x1ab574)
#define ORANGE RGB(0xe38b22)
#define RED RGB(0xdf5059)
typedef struct { uint32_t *p; int y; bool clip; int split; } Row;
typedef const unsigned char *Mask;
static void bar(Row r,int x,int w,uint32_t color) {
    int end=limit(x+w,0,r.clip?PAGE_X+PAGE_W-5:WIDTH);
    int start=r.clip?PAGE_X+5:0;
    for(int i=x<start?start:x;i<end;i++) r.p[i]=color;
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
    int left=r.clip?PAGE_X+5:0,right=r.clip?PAGE_X+PAGE_W-5:WIDTH;
    for(int i=x<left?left-x:0;i<m[0] && x+i<right;i++) {
        int n=row*m[0]+i, a=m[2+n/2];
        a=n%2?a&15:a>>4;
        if(a==0) continue;
        uint32_t fg=r.split && x+i<r.split?BASE:color;
        if(a==15) { r.p[x+i]=fg; continue; }
        uint32_t bg=r.p[x+i],b=16-a;
        uint32_t rb=(((bg&0xff00ff)*b+(fg&0xff00ff)*a)>>4)&0xff00ff;
        uint32_t g=(((bg&0xff00)*b+(fg&0xff00)*a)>>4)&0xff00;
        r.p[x+i]=0xff000000|rb|g;
    }
}
static const uint32_t palette[]={RGB(0x92caff), MINT, RGB(0xffbc95), RGB(0xd9baff), RGB(0xffadc5)};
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
    if(!wifi_is_on(v) || !v->ip) { text(r,x,y,"No IP address",SOFT); return; }
    for(int k=0;k<4;k++) x=reading(r,x,y,(v->ip>>(8*k))&255,k<3?".":"",WHITE);
    if(port>0) reading(r,text(r,x,y,":",SOFT),y,port,"",WHITE);
}
/* All glass shading comes from local color stops, including the surfaces
 * under the sliders. Panel rendering never samples a game frame. */
static uint32_t mix64(uint32_t a,uint32_t b,unsigned t) {
    uint32_t rb=(((a&0xff00ff)*(64-t)+(b&0xff00ff)*t)>>6)&0xff00ff;
    uint32_t g=(((a&0xff00)*(64-t)+(b&0xff00)*t)>>6)&0xff00;
    return 0xff000000|rb|g;
}
static void background(Row r,int left,int right) {
    int j=r.y/32;
    unsigned t=(r.y%32)*2;
    for(int i=left/64;i*64<right;i++) {
        uint32_t a=mix64(glass_grid[j][i],glass_grid[j+1][i],t);
        uint32_t b=mix64(glass_grid[j][i+1],glass_grid[j+1][i+1],t);
        int end=limit(right-64*i,0,64);
        for(int k=limit(left-i*64,0,64);k<end;k+=2) {
            uint32_t col=mix64(a,b,k);
            r.p[i*64+k]=col;
            if(k+1<end) r.p[i*64+k+1]=col;
        }
    }
}
static void glass(Row r,int x,int y,int w,int h,int radius,bool pressed) {
    int d=r.y-y;
    if(d<0 || d>=h) return;
    int inset=0;
    if(d>=h/2) d=h-1-d;
    if(d<radius) {
        int u=radius*2-1-2*d,b=radius*2-1;
        while(b*b+u*u>4*radius*radius) { inset++; b-=2; }
    }
    int l=x+inset,end=x+w-inset;
    uint32_t tone=pressed?RGB(0x7b94c4):RGB(0x121934);
    for(int i=l;i<end;i++) r.p[i]=mix64(r.p[i],tone,33);
    if(!d) for(int i=l;i<end;i++) r.p[i]=mix64(r.p[i],WHITE,10);
    else if(l<end) {
        r.p[l]=mix64(r.p[l],WHITE,10);
        r.p[end-1]=mix64(r.p[end-1],WHITE,9);
    }
}
static int small_width(const char *s) {
    int w=0;
    for(;*s;s++) {
        unsigned n=(unsigned char)*s;
        w+=glyphs[(n<32 || n>126?'?':n)-32][0];
    }
    return w;
}
static void caption(Row r,int x,int y,const char *s,uint32_t col) {
    if(r.y>=y && r.y<y+23) label(r,x-small_width(s)/2,y,s,col);
}
static Mask const icons[MUSIC+1]={0,i_volume,i_dim,i_awake,i_wifi,i_plane,i_bluetooth,i_reboot,
    i_off,i_net,i_phones,i_ftp,i_ssh,i_cpu,i_fps,i_shot,i_touch,i_battery,i_storage,i_sleep,i_settings,
    [STYLE]=i_style,[MUSIC]=i_music};
static const char *const names[MUSIC+1]={"","Sound","Dim","Keep awake","Wi-Fi","Airplane","Bluetooth","Reboot",
    "Power off","Network","BT devices","FTP server","SSH server","CPU profile","FPS","Screenshot","Rear touch",
    "Battery","Storage","Sleep","Settings",[STYLE]="Style",[MUSIC]="Music"};
static const char *const timer[]={"Off","5 min","15 min","30 min","1 hour","2 hours"};
static const uint32_t colors[]={RGB(0x1085ff),RGB(0x008e83),RGB(0xd06622),RGB(0x8050df),RGB(0xd23276)};
static uint32_t accent(const View *v) { return colors[v->prefs.accent]; }
static const char *state(int n) { return n<0?"Unavailable":n?"On":"Off"; }
static bool enabled(const View *v,int id) {
    switch(id) {
    case WIFI: return wifi_is_on(v);
    case BLUETOOTH: return v->bluetooth==1 && !v->flight;
    case FLIGHT: return v->flight==1;
    case AWAKE: return v->timer!=0;
    case FPS: return v->fps_on;
    case DIM: return v->dim;
    case SOUND: return v->volume>0 && !v->audio_offline;
    case TOUCHPAD: return v->rear_locked;
    case FTP: return v->ftp==1;
    case SSH: return v->ssh==1;
    default: return false;
    }
}
static const char *feedback(const View *v,int id) {
    if(v->detail==EDIT) return 0;
    if(v->confirm==id) {
        if(id==OFF || id==REBOOT) return v->progress==100?"Release":"Hold to confirm";
        return "Tap again";
    }
    if(v->radio_error==id) return "Try again";
    if(id==SHOT && v->shot) return v->shot<0?"Save failed":"Saved";
    return 0;
}
static void header(Row r,const View *v) {
    /* Reserve the top left corner for the LOLIcon frame and battery counters. */
    int inset=v->allow_500?60:0;
    if(v->detail==EDIT) {
        label(r,inset+36,21,"Cancel",WHITE);
        center(r,WIDTH/2,16,"Edit layout",WHITE);
        glass(r,805,10,128,46,23,v->pressed==SAVE_ORDER);
        center(r,869,17,"Save",WHITE);
        return;
    }
    if(v->detail) {
        text(r,inset+38,17,"<  Back to tiles",WHITE);
        glass(r,872,10,46,46,23,v->pressed==CLOSE);
        mask(r,877,15,i_close,WHITE);
        return;
    }
    if(v->minutes>=0) {
        int m=v->minutes%60;
        int x=reading(r,inset+33,16,clock_hour(v->minutes),":",WHITE);
        if(m<10) x=text(r,x,16,"0",WHITE);
        x=reading(r,x,16,m,"",WHITE);
        label(r,x+6,23,clock_pm(v->minutes)?"PM":"AM",WHITE);
    }
    mask(r,inset+139,21,small_wifi,enabled(v,WIFI)?WHITE:RGB(0x8398b6));
    number(r,inset+171,21,v->battery,"%",WHITE);
    pill(r,inset+222,25,32,16,4,SOFT);
    pill(r,inset+223,26,30,14,3,BASE);
    pill(r,inset+255,30,2,6,1,SOFT);
    if(v->battery>0) pill(r,inset+224,27,limit(v->battery*28/100,2,28),12,2,
        v->charging?MINT:v->battery<=15?RGB(0xff917d):WHITE);
    glass(r,780,11,98,44,22,v->pressed==EDIT);
    mask(r,787,15,i_pen,WHITE); label(r,823,21,"Edit",WHITE);
    glass(r,892,11,44,44,22,v->pressed==POWER_MENU);
    mask(r,902,21,small_off,WHITE);
}
static void subtitle(Row r,const View *v,int id,int x,int at) {
    int y=111;
    const char *s=feedback(v,id);
    if(v->confirm==id && (id==OFF || id==REBOOT) && v->progress<100) s="Hold now";
    if(v->detail==EDIT) s=v->picked==at?"Selected":v->picked<0?"Select":"Swap here";
    if(!s) switch(id) {
    case PROFILE: number(r,x,y,v->clocks[0]," MHz",SOFT); return;
    case BATTERY:
        if(v->charging) s="Charging";
        else if(v->remaining>0 && v->remaining<6000) {
            int end=number(r,x,y,v->remaining/60,"h ",SOFT);
            number(r,end,y,v->remaining%60,"m left",SOFT); return;
        } else { number(r,x,y,v->battery,"%",SOFT); return; }
        break;
    case WIFI: s=wifi_status(v); break;
    case BLUETOOTH: s=v->flight==1?"Airplane on":state(v->bluetooth); break;
    case FLIGHT: s=state(v->flight); break;
    case AWAKE: s=timer[v->timer]; break;
    case NETWORK: s=wifi_status(v); break;
    case FTP: case SSH: s=state(id==FTP?v->ftp:v->ssh); break;
    case TOUCHPAD: s=v->rear_off?"Off":v->rear_locked?"Paused":"On"; break;
    case DIM: case FPS: s=state(enabled(v,id)); break;
    case SOUND: s=v->audio_offline?"Offline":v->volume?"On":"Muted"; break;
    case REBOOT: case OFF: case SLEEP: s="Tap to arm"; break;
    case SHOT: s="Capture"; break;
    default: s="Open"; break;
    }
    label(r,x,y,s,v->confirm==id?RGB(0xffd198):SOFT);
}
/* Test the sweep on just the two thin edges of this scanline. */
static void hold_ring(Row r,const View *v,int id,int cx,int cy,int radius) {
    int dy=r.y-cy;
    if(v->pressed!=id || !v->progress || dy< -radius || dy>radius) return;
    int outer=radius,inner=radius-4;
    while(outer*outer+dy*dy>radius*radius) outer--;
    while(inner>0 && inner*inner+dy*dy>(radius-4)*(radius-4)) inner--;
    const signed char *tip=ring_tip[limit(v->progress,0,100)];
    for(int i=inner;i<=outer;i++) for(int sign=-1;sign<=1;sign+=2) {
        int dx=i*sign;
        bool first=dx>0 || (dx==0 && dy<0);
        bool before=dx*tip[1]>=dy*tip[0];
        bool lit=v->progress<=50?(first && before):(first || before);
        bar(r,cx+dx,1,lit?MINT:RGB(0x647da1));
    }
}
static void pinned(Row r,const View *v) {
    bool edit=v->detail==EDIT;
    for(int i=0;i<4;i++) {
        int id=edit?v->draft[i]:v->prefs.order[i],x=pin_x(i),w=pin_width(i);
        bool selected=edit && v->picked==i;
        glass(r,x,PIN_Y,w,PIN_H,v->prefs.shape==1?15:44,selected||v->pressed==id);
        uint32_t a=id==BATTERY?RGB(0x31c967):id==PROFILE?RGB(0x8065fa):
                   id==OFF || id==REBOOT?RGB(0xcc4949):accent(v);
        if((id==WIFI || id==BLUETOOTH || id==FPS || id==FLIGHT) && !enabled(v,id)) a=RGB(0x526583);
        if(selected) pill(r,x+10,76,68,68,34,WHITE);
        pill(r,x+13,79,62,62,31,a);
        mask(r,x+26,92,icons[id],WHITE);
        hold_ring(r,v,id,x+44,110,38);
        Mask heading=id==WIFI?pin_wifi:id==BLUETOOTH?pin_bt:id==PROFILE?pin_cpu:id==BATTERY?pin_battery:0;
        if(heading) mask(r,x+84,85,heading,WHITE);
        else if(measure_text(names[id])>w-119) label(r,x+85,86,names[id],WHITE);
        else text(r,x+85,81,names[id],WHITE);
        subtitle(r,v,id,x+85,i);
        int d=r.y-110;
        if(d>=-6 && d<=6) bar(r,x+w-18-(d<0?-d:d),3,SOFT);
    }
}
static void shortcuts(Row r,const View *v) {
    bool edit=v->detail==EDIT;
    int start=v->offset/PAGE_W*4+4;
    r.clip=true;
    for(int i=start;i<TILES && i<start+8;i++) {
        int x=shortcut_x(i%4)+(i/4-1)*PAGE_W-v->offset;
        if(x<PAGE_X-62 || x>PAGE_X+PAGE_W+62) continue;
        int id=edit?v->draft[i]:v->prefs.order[i];
        bool on=edit?v->picked==i:enabled(v,id);
        int size=v->pressed==id?34:38;
        int radius=v->pressed==id && v->progress?size:v->prefs.shape==1?12:v->prefs.shape==2?23:size;
        uint32_t fg=on?(id==AWAKE?RGB(0xf08000):accent(v)):id==OFF?RGB(0xff8b89):WHITE;
        uint32_t bg=on?WHITE:v->confirm==id?RGB(0x994239):v->pressed==id?RGB(0x7188ae):RGB(0x475b80);
        pill(r,x-size,224-size,size*2,size*2,radius,bg);
        mask(r,x-18,206,icons[id],fg);
        const char *s=feedback(v,id);
        if(!s && !edit) {
            if(id==AWAKE && v->timer) s=timer[v->timer];
            if(id==TOUCHPAD && v->rear_locked) s=v->rear_off?"Rear off":"Rear paused";
            if((id==SSH && v->ssh<0) || (id==FTP && v->ftp<0)) s="Unavailable";
        }
        caption(r,x,271,s?s:names[id],v->confirm==id?RGB(0xffd198):WHITE);
        hold_ring(r,v,id,x,224,41);
    }
    for(int i=0;i<PAGES;i++) pill(r,242+15*i,312,8,8,4,RGB(0x697994));
    pill(r,242+15*v->offset/PAGE_W,312,8,8,4,WHITE);
}
static void slider(Row r,const View *v,bool audio) {
    int y=audio?AUDIO_Y:LIGHT_Y,d=r.y-y;
    if(!audio) hold_ring(r,v,DIM,TOGGLE_X,y,34);
    if(d< -30 || d>=30) return;
    bool offline=audio&&(v->audio_offline||v->volume<0);
    int n=audio?v->volume:v->light,max=audio?30:100;
    int end=SLIDER_X+limit(n,0,max)*(SLIDER_END-SLIDER_X)/max;
    int z=d<0?-d-1:d,b=30;
    while(b*b+z*z>30*30 && b>0) b--;
    int x=SLIDER_X+30-b,last=SLIDER_END-30+b;
    uint32_t dark=RGB(0x535f82);
    bar(r,x,last-x,dark);
    bar(r,x,limit(end-x,0,last-x),offline?SOFT:WHITE);
    r.split=end;
    mask(r,SLIDER_X+15,y-18,audio?i_volume:i_sun,WHITE);
    if(offline) label(r,SLIDER_END-78,y-11,"Offline",WHITE);
    else {
        char buf[6],*p=buf+5;
        *p=0;if(!audio)*--p='%';
        int value=n;
        do { *--p='0'+value%10; value/=10; } while(value);
        label(r,SLIDER_END-19-small_width(p),y-11,p,WHITE);
    }
    r.split=0;
    if(audio && v->ceiling==21) bar(r,SLIDER_X+205,2,RGB(0xffbd82));
    int button=audio?SOUND:DIM;
    bool active=audio?!offline&&!v->volume:v->dim;
    int rad=v->pressed==button?27:30;
    pill(r,TOGGLE_X-rad,y-rad,rad*2,rad*2,rad,active?WHITE:dark);
    mask(r,TOGGLE_X-18,y-18,audio?i_mute:i_sleep,active?accent(v):offline?SOFT:WHITE);
}
static void editor(Row r,const View *v) {
    if(v->radio_error==EDIT) center(r,730,192,"Save failed. Try again.",RGB(0xffbe99));
    else if(v->picked<0) center(r,730,192,"Tap a tile to move it.",WHITE);
    else {
        center(r,730,178,names[v->draft[v->picked]],WHITE);
        caption(r,730,217,"Tap another tile to swap. Swipe for more.",SOFT);
    }
    int reset_x=v->has_legacy?631:730;
    glass(r,reset_x-89,260,179,59,29,v->pressed==RESET_ORDER);
    center(r,reset_x,274,"Reset order",WHITE);
    if(v->has_legacy) {
        glass(r,732,260,187,59,29,v->pressed==OLD_ORDER);
        center(r,825,274,"Old order",WHITE);
    }
}
static void power_menu(Row r,const View *v) {
    static const int ids[]={SLEEP,REBOOT,OFF};
    center(r,480,73,"Power",WHITE);
    for(int i=0;i<3;i++) {
        int x=144+228*i,id=ids[i];
        const char *s=feedback(v,id);
        glass(r,x,128,216,129,32,v->pressed==id || v->confirm==id);
        mask(r,x+90,151,icons[id],id==OFF?RGB(0xff8984):WHITE);
        center(r,x+108,196,s?s:names[id],s?RGB(0xffd198):WHITE);
        if(v->confirm==id&&v->progress) pill(r,x+25,235,166*v->progress/100,4,2,MINT);
    }
    center(r,480,291,"Save your progress before restarting or shutting down.",SOFT);
}
/* Submenu controls reuse the pinned tiles' colored medallions. Active
 * controls use the white surface from the shortcut strip. */
static void control(Row r,int x,int y,int w,int h,bool active,bool pressed) {
    if(active) pill(r,x,y,w,h,h/2,pressed?SOFT:WHITE);
    else glass(r,x,y,w,h,h/2,pressed);
}
static void badge(Row r,int x,int y,int radius,Mask icon,uint32_t tint) {
    pill(r,x-radius,y-radius,2*radius,2*radius,radius,tint);
    mask(r,x-12,y-12,icon,WHITE);
}
static void profile_panel(Row r,const View *v) {
    static const char *const names[]={"CPU","GPU","Bus","XBAR"};
    static const char *const preset[]={"Saver","Balanced","Performance"};
    static const char *const speeds[]={"222 MHz","333 MHz","444 MHz"};
    static Mask const modes[]={small_battery,small_balance,small_fps};
    glass(r,130,31,700,306,39,false);
    pill(r,157,46,40,40,20,VIOLET);
    mask(r,159,48,i_cpu,WHITE);
    text(r,211,50,"CPU profile",WHITE);
    glass(r,618,45,123,42,21,v->pressed==STATS);
    caption(r,679,54,"FPS stats",WHITE);
    glass(r,766,48,36,36,18,v->pressed==BACK);
    mask(r,766,48,i_close,WHITE);
    for(int i=0;i<4;i++) {
        int x=238+i*161;
        glass(r,x-77,103,154,84,34,v->pressed==CLOCK_CPU+i);
        caption(r,x,119,names[i],SOFT);
        int val=v->clocks[i];
        reading(r,x-(val>=100?49:43),142,val," MHz",WHITE);
    }
    for(int i=0;i<3;i++) {
        int x=262+i*218;
        bool active=v->profile==i+1;
        control(r,x-104,204,208,68,active,v->pressed==SECOND+i);
        badge(r,x-71,238,22,modes[i],i==0?GREEN:i==1?accent(v):VIOLET);
        if(i==2) mask(r,x+23-preset_fast[0]/2,212,preset_fast,active?BASE:WHITE);
        else center(r,x+23,210,preset[i],active?BASE:WHITE);
        caption(r,x+23,239,speeds[i],active?RGB(0x344a6c):SOFT);
    }
    if(v->clock_status==CLOCK_REJECTED || v->clock_status==CLOCK_CHANGED)
        label(r,365,55,v->clock_status==CLOCK_CHANGED?"Clock changed":"Request rejected",RGB(0xffc28b));
    bool reset=v->clock_status==CLOCK_RESTORED;
    glass(r,350,281,260,49,24,v->pressed==FIRST);
    mask(r,378,293,small_reboot,reset?MINT:SOFT);
    center(r,498,289,reset?"All clocks reset":"Reset to default",reset?MINT:WHITE);
}
static void button(Row r,const View *v,int col,int y,int h,int target,const char *str,bool active) {
    if(r.y<y || r.y>=y+h) return;
    int x=TILE_X+col*TILE_STEP;
    Mask icon=small_back;
    uint32_t tint=RGB(0x526cb5);
    if(col!=3 || v->detail==MUSIC || (v->detail==TUNE && target==FOURTH)) {
        tint=accent(v);
        switch(v->detail) {
        case TOUCHPAD:
            icon=col==0?small_touch:col==1?small_awake:small_off;
            tint=col==0?GREEN:col==1?ORANGE:RED;
            break;
        case TUNE:
            icon=target==RESET_CLOCK?small_reboot:col==0?small_minus:col==2?small_plus:small_apply;
            tint=col==3?GREEN:VIOLET;
            break;
        case STYLE:
            icon=col==0?small_style:col==1?small_shape:small_reboot;
            break;
        case MUSIC:
            icon=col==0?small_prev:col==2?small_next:col==3?small_music:
                 v->music.state==MUSIC_PLAYING?small_pause:small_play;
            tint=col==3?RGB(0xd44170):accent(v);
            break;
        case NETWORK: icon=small_net; break;
        case SETTINGS: icon=small_reboot; tint=ORANGE; break;
        case STATS: icon=col==0?small_fps:small_reboot; break;
        case DEVICES: icon=col==0?small_back:col==1?small_forward:small_bluetooth; break;
        case FTP: icon=small_ftp; break;
        case SSH: icon=small_ssh; break;
        }
    }
    int cy=y+h/2;
    control(r,x,y,TILE_W,h,active,v->pressed==target);
    badge(r,x+(h==50?27:36),cy,h==50?18:24,icon,tint);
    int cx=x+(h==50?127:132);
    if(measure_text(str)>(h==50?148:136)) caption(r,cx,cy-11,str,active?BASE:WHITE);
    else center(r,cx,cy-16,str,active?BASE:WHITE);
}
static void song_line(Row r,int y,const char *s,uint32_t color) {
    if(r.y<y || r.y>=y+31) return;
    int x=180;
    for(;*s;s++) {
        Mask g=big_glyph((unsigned char)*s);
        if(x+g[0]>688) { text(r,x,y,"...",color); break; }
        mask(r,x,y,g,color);
        x+=g[0];
    }
}
static void music_panel(Row r,const View *v) {
    const MusicInfo *m=&v->music;
    bool loaded=has_track(m),playing=m->state==MUSIC_PLAYING;
    glass(r,36,73,888,136,42,false);
    pill(r,63,93,96,96,32,RGB(0xd44170));
    mask(r,93,123,i_music,WHITE);
    song_line(r,91,loaded && *m->title?m->title:"Music",WHITE);
    song_line(r,126,loaded?(*m->artist?m->artist:"PS Vita Music"):
        m->state==MUSIC_LOADING?"Checking player...":
        m->state==MUSIC_EMPTY?"Open Music and choose a song to get started.":"Player unavailable",SOFT);
    if(loaded) {
        caption(r,816,98,playing?"Playing":"Paused",playing?MINT:SOFT);
        if(m->duration && m->duration<=86400) {
            unsigned pos=m->position>m->duration?m->duration:m->position;
            int x=number(r,774,132,pos/60,":",SOFT);
            if(pos%60<10) x=label(r,x,132,"0",SOFT);
            x=number(r,x,132,pos%60," / ",SOFT);
            x=number(r,x,132,m->duration/60,":",SOFT);
            if(m->duration%60<10) x=label(r,x,132,"0",SOFT);
            number(r,x,132,m->duration%60,"",SOFT);
            pill(r,180,174,703,6,3,RGB(0x647899));
            int w=(int)(703u*pos/m->duration);
            if(w>=6) pill(r,180,174,w,6,3,MINT);
        }
        button(r,v,0,225,77,FIRST,"Previous",false);
        button(r,v,1,225,77,SECOND,playing?"Pause":"Play",true);
        button(r,v,2,225,77,THIRD,"Next",false);
    }
    button(r,v,3,225,77,FOURTH,"Open Music",!loaded);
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
        static Mask const icons[]={small_cpu,small_gpu,small_bus,small_xbar};
        control(r,x,119,TILE_W,86,selected,v->pressed==CLOCK_CPU+i);
        badge(r,x+38,162,24,icons[i],VIOLET);
        caption(r,x+130,134,names[i],selected?RGB(0x344a6c):SOFT);
        int val=v->clocks[i];
        reading(r,x+130-(val>=100?49:43),158,val," MHz",selected?BASE:WHITE);
    }
}
static void network_button(Row r,const View *v,int x,int y,int w,int action,const char *str) {
    glass(r,x,y,w,46,23,v->pressed==action);
    center(r,x+w/2,y+7,str,WHITE);
}
static void network_list(Row r,const View *v) {
    const WifiPage *p=&v->networks;
    bool online=wifi_is_on(v);
    bool busy=p->status==NET_SEARCH || p->status==NET_JOINING;
    uint32_t a=palette[v->prefs.accent];
    mask(r,37,75,i_wifi,a);
    text(r,90,76,"Saved Wi-Fi nearby",WHITE);
    if(!busy) {
        network_button(r,v,564,69,177,WIFI_INFO,"Network info");
        if(online) network_button(r,v,753,69,171,WIFI_REFRESH,"Refresh");
    }
    if(!online || p->status==NET_SEARCH || !p->count) {
        const char *msg=v->flight==1?"Turn off Airplane mode to use Wi-Fi.":
            !online?"Turn on Wi-Fi, then tap Refresh.":
            p->status==NET_SEARCH?"Looking for saved networks...":
            p->status==NET_TIMEOUT?"Wi-Fi did not respond. Tap Refresh to retry.":
            p->status==NET_UNSUPPORTED?"Wi-Fi list unavailable on this firmware.":
            p->status==NET_NO_PROFILES?"No saved profiles could be read.":
            p->status==NET_BUSY?"Wi-Fi is busy. Tap Refresh to retry.":
            p->status==NET_PARTIAL?"Scan unavailable. Tap Refresh to retry.":
            p->status==NET_IDLE?"Tap Refresh to search.":"No saved networks in range.";
        center(r,480,183,msg,WHITE);
        center(r,480,226,"Save new networks in Settings > Network > Wi-Fi Settings.",SOFT);
        return;
    }
    for(int i=0;i<WIFI_ROWS;i++) {
        const WifiRow *row=&p->rows[i];
        if(!row->slot) break;
        int y=121+i*60;
        if(r.y<y || r.y>=y+54) continue;
        bool current=row->slot==p->connected,joining=row->slot==p->joining;
        glass(r,36,y,888,54,21,v->pressed==WIFI_ROW+i || joining);
        mask(r,55,y+15,small_wifi,current?MINT:SOFT);
        if(measure_text(row->name)>600) label(r,96,y+15,row->name,WHITE);
        else text(r,96,y+11,row->name,WHITE);
        center(r,810,y+11,joining?"Connecting...":current?"Connected":busy?"":"Connect",
               current?MINT:a);
    }
    if(busy) return;
    if(p->start>0) network_button(r,v,36,308,183,WIFI_PREV,"Previous");
    if(p->start+WIFI_ROWS<p->count) network_button(r,v,741,308,183,WIFI_NEXT,"Next");
    if(p->status==NET_FAILED) center(r,480,315,"Could not connect. Try again.",RGB(0xffbe99));
    else if(p->status>=NET_PARTIAL) center(r,480,315,"Scan unavailable. Tap Refresh.",SOFT);
    else caption(r,480,319,"Tap a saved network to connect.",SOFT);
}
static void detail(Row r,const View *v) {
    int id=v->detail;
    const char *buttons[4]={0,0,0,"Back"};
    uint32_t a=palette[v->prefs.accent];
    int selected=-1;
    static Mask const titles[STATS+1]={
        [SETTINGS]=h_settings,[STATS]=h_stats,[TUNE]=h_tune,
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
        text(r,38,140,"Tap the accent or shape to cycle through the options.",WHITE);
        buttons[0]="Accent"; buttons[1]=v->prefs.shape==1?"Square":v->prefs.shape?"Pill":"Rounded";
        buttons[2]="Reset style"; selected=0; break;
    case NETWORK: {
        bool on=wifi_is_on(v);
        int x=text(r,38,122,"Status   ",SOFT);
        x=text(r,x,122,wifi_status(v),on?MINT:WHITE);
        if(on && v->ip) address(r,v,x+32,122,0);
        const char *hint=v->flight==1?"Turn off Airplane mode to use Wi-Fi.":
            v->wifi_pending?"Waiting for the Wi-Fi setting to change.":
            !wifi_can_toggle(v)?"Wi-Fi status is unavailable.":
            on?"Tap Wi-Fi to turn it off and disconnect.":"Tap Wi-Fi to turn it on.";
        text(r,38,165,hint,SOFT);
        control(r,TILE_X,225,TILE_W,77,on,v->pressed==FIRST);
        badge(r,TILE_X+36,263,24,small_wifi,on?accent(v):RGB(0x526583));
        center(r,TILE_X+132,233,"Wi-Fi",on?BASE:WHITE);
        caption(r,TILE_X+132,265,wifi_status(v),on?RGB(0x344a6c):SOFT);
        if(!v->wifi_pending) buttons[1]="Saved Wi-Fi";
        if(on && v->ip && (v->rx>=0 || v->tx>=0)) {
            int end=number(r,label(r,40,322,"Down  ",SOFT),322,v->rx," KB/s",WHITE);
            number(r,label(r,end+36,322,"Up  ",SOFT),322,v->tx," KB/s",WHITE);
        }
        break;
    }
    case FTP: case SSH: {
        int n=id==SSH?v->ssh:v->ftp;
        address(r,v,39,122,id==SSH?v->port:1337);
        text(r,39,165,id==SSH?"Stopping SSH disconnects active sessions.":
             "FTP is unencrypted. Finish transfers before stopping.",SOFT);
        if(n>=0) buttons[0]=v->confirm==FIRST?"Tap to confirm":n?"Stop server":"Start server";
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
    case TUNE: {
        const char *status="Tap a clock to tune it.";
        uint32_t color=SOFT;
        if(v->clock_status==CLOCK_REJECTED) { status="Request rejected or overridden"; color=RGB(0xffb899); }
        else if(v->clock_status==CLOCK_CHANGED) { status="Another app changed the clock"; color=RGB(0xffb899); }
        else if(v->clock_status==CLOCK_OK) { status="Applied"; color=a; }
        else if(v->clock_status==CLOCK_RESTORED) { status="Clock reset"; color=a; }
        text(r,311,79,status,color);
        clock_cards(r,v);
        button(r,v,3,310,50,RETURN_PROFILE,"Back",false);
        buttons[0]="Lower"; buttons[2]="Higher";
        buttons[3]=v->confirm==FOURTH?"Confirm":"Apply";
        if(v->pending_mhz>0) selected=3;
        reading(r,313,247,v->pending_mhz," MHz",a);
        bool boost=v->domain==CPU_CLOCK && v->pending_mhz==500;
        button(r,v,0,310,50,RESET_CLOCK,"Reset to default",false);
        text(r,269,318,boost?"500 MHz may increase heat.":
             v->domain==CPU_CLOCK && !v->allow_500?"500 MHz requires LOLIcon.":"Apply changes this clock only.",
             boost?RGB(0xffb899):SOFT);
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
        text(r,38,122,v->rear_off?"Rear touch is off until you turn it back on.":
             v->rear_locked?"Rear touch is paused.":"Rear touch is on.",WHITE);
        if(v->rear_locked && !v->rear_off) reading(r,38,165,v->seconds," seconds left",a);
        else text(r,38,165,"Off stays in effect after sleep and restart.",SOFT);
        buttons[0]="On"; buttons[1]="Pause 5 min"; buttons[2]="Off";
        selected=v->rear_off?2:v->rear_locked?1:0;
        label(r,38,319,"The front touchscreen stays on.",SOFT);
        break;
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
    Row r={pixels,y,false,0};
    bar(r,0,92,BASE);
    number(r,10,4,fps," FPS",MINT);
}
/* Copy only the solid part of each rounded row over the current frame. */
int notice_row(bool enabled,int y,uint32_t *pixels) {
    if((unsigned)y>=NOTICE_H) return NOTICE_W/2;
    Row r={pixels,y,false,0};
    int edge=y<NOTICE_H/2?y:NOTICE_H-1-y;
    int inset=0, radius=NOTICE_H/2;
    while((radius-inset)*(radius-inset)+(radius-edge)*(radius-edge)>radius*radius)
        ++inset;
    bar(r,0,NOTICE_W,BASE);
    pill(r,19,13,12,12,6,enabled?MINT:ORANGE);
    caption(r,106,7,enabled?"VitaShade on":"VitaShade off",WHITE);
    return inset;
}
enum { TOP=1, PINS=2, STRIP=4, LEVELS=8, HANDLE=16, FULL=31 };
static void render_band(const View *v,int y,uint32_t *pixels,unsigned bands) {
    Row r={pixels,y,false,0};
    if(y<0 || y>=PANEL) { bar(r,0,WIDTH,BASE); return; }
    if(v->detail && v->detail!=EDIT) {
        background(r,0,WIDTH);
        if(v->detail==PROFILE) profile_panel(r,v);
        else if(y<PIN_Y) header(r,v);
        else if(v->detail==MUSIC) music_panel(r,v);
        else if(v->detail==POWER_MENU) power_menu(r,v);
        else if(v->detail==WIFI_LIST) network_list(r,v);
        else detail(r,v);
        return;
    }
    if(y<PIN_Y) { background(r,0,WIDTH); header(r,v); }
    else if(y<TILE_Y) {
        background(r,0,WIDTH);
        if(y<PIN_Y+PIN_H) pinned(r,v);
    } else if(y<TILE_Y+TILE_H) {
        if(bands&STRIP) {
            background(r,0,518);
            glass(r,PAGE_X,TILE_Y,PAGE_W,TILE_H,44,false);
            shortcuts(r,v);
        }
        if(bands&LEVELS) {
            background(r,518,WIDTH);
            glass(r,524,TILE_Y,412,TILE_H,44,false);
            if(v->detail==EDIT) editor(r,v);
            else slider(r,v,y>252);
        }
    } else {
        background(r,0,WIDTH);
        pill(r,407,348,146,6,3,WHITE);
    }
}
void render_row(const View *v,int y,uint32_t *pixels) { render_band(v,y,pixels,FULL); }
static unsigned press_band(const View *v,int target) {
    if(!target) return 0;
    if(target==LIGHT || target==AUDIO) return LEVELS;
    if(target==PICK_TILE) return 0;
    if(target==RESET_ORDER || target==OLD_ORDER || target==SAVE_ORDER) return TOP|LEVELS;
    if(target==POWER_MENU) return TOP;
    unsigned result=target==SOUND || target==DIM?LEVELS:target==EDIT?TOP:0;
    for(int i=0;i<TILES;i++) if(v->prefs.order[i]==target) result|=i<4?PINS:STRIP;
    return result;
}
/* Panning touches just the left strip. The two slider tracks, pinned controls
 * and static color field are reused between frames. No work for a reveal alone. */
int refresh_panel(PanelCache *cache,const View *v,uint32_t *canvas) {
    View *old=&cache->last;
    unsigned dirty=0;
    if(cache->valid) {
        old->fps=v->fps;
        old->reveal=v->reveal;
        if(v->detail!=NETWORK) { old->rx=v->rx; old->tx=v->tx; }
        if((!v->detail || v->detail==EDIT) && old->detail==v->detail) {
            if(old->offset!=v->offset) { old->offset=v->offset; dirty|=STRIP; }
            if(old->light!=v->light) { old->light=v->light; dirty|=LEVELS; }
            if(old->volume>0 && v->volume>0 && old->volume!=v->volume) {
                old->volume=v->volume; dirty|=LEVELS;
            }
            if(old->pressed!=v->pressed || old->progress!=v->progress) {
                old->progress=v->progress;
                dirty|=press_band(v,old->pressed)|press_band(v,v->pressed);
                old->pressed=v->pressed;
            }
            if(old->minutes!=v->minutes) { old->minutes=v->minutes; dirty|=TOP; }
            if(old->battery!=v->battery || old->remaining!=v->remaining || old->charging!=v->charging) {
                old->battery=v->battery; old->remaining=v->remaining; old->charging=v->charging;
                dirty|=TOP|PINS;
            }
            if(old->clocks[0]!=v->clocks[0]) { old->clocks[0]=v->clocks[0]; dirty|=PINS; }
        }
    }
    if(!cache->valid || memcmp(old,v,sizeof *v)) dirty=FULL;
    if(!dirty) return 0;
    int updated=0;
    for(int y=0;y<PANEL;y++) {
        unsigned band=y<PIN_Y?TOP:y<TILE_Y?PINS:y<TILE_Y+TILE_H?STRIP|LEVELS:HANDLE;
        if((dirty&band)==0) continue;
        render_band(v,y,canvas+y*WIDTH,dirty);
        updated++;
    }
    cache->valid=true;
    *old=*v;
    return updated;
}

void scaled_row(const View *v,unsigned i,unsigned w,unsigned h,uint32_t *row) {
    int y=PANEL-v->reveal+(int)(i*HEIGHT/h);
    render_row(v,y,row);
    if(w<WIDTH) {
        unsigned stride=(WIDTH<<16)/w;
        for(unsigned j=0;j<w;j++) row[j]=row[(j*stride)>>16];
    }
}
