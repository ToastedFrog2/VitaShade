#include "shade.h"
#include "art.h"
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
static void header(Row r,const View *v) {
    mask(r,36,15,title,WHITE);
    if(v->minutes>=0) {
        int h=v->minutes/60,m=v->minutes%60;
        mask(r,646,23,digits[h/10],WHITE); mask(r,658,23,digits[h%10],WHITE);
        mask(r,671,23,digits[10],SOFT); mask(r,679,23,digits[m/10],WHITE);
        mask(r,691,23,digits[m%10],WHITE);
    }
    pill(r,735,30,32,17,4,SOFT);
    pill(r,737,32,28,13,2,BASE);
    pill(r,768,35,3,7,1,SOFT);
    if(v->battery>0) pill(r,739,34,limit(v->battery*24/100,2,24),9,1,
                          v->charging?MINT:v->battery<=15?RGB(0xff987c):WHITE);
    value(r,837,23,v->battery,true);
    pill(r,871,13,52,52,26,v->pressed==CLOSE?RGB(0x455269):CARD);
    mask(r,879,21,i_close,WHITE);
}
static void tile(Row r,const View *v,int id,Mask icon,Mask name,Mask status,bool active) {
    int x=TILE_X+((id-SOUND)%4)*TILE_STEP+(id>=FLIGHT?WIDTH:0)-v->offset;
    if(x+TILE_W<=0 || x>=WIDTH) return;
    bool power=id==REBOOT || id==OFF;
    bool armed=v->confirm==id;
    if(armed) {
        status=power?(v->progress==100?s_release:s_hold):s_again;
        active=true;
    } else if(v->radio_error==id) status=s_error;
    uint32_t bg=armed?RGB(0xffb899):active?(id==AWAKE?BLUE:MINT):CARD;
    if(id==v->pressed && !armed) bg=active?RGB(0xc0ffed):RGB(0x43536a);
    pill(r,x,TILE_Y,TILE_W,TILE_H,28,bg);
    uint32_t fg=active?INK:WHITE;
    mask(r,x+18,TILE_Y+27,icon,active?INK:power?RGB(0xffb899):BLUE);
    if(armed && power) {
        pill(r,x+25,TILE_Y+75,163,4,2,RGB(0xcd866a));
        if(v->progress>2) pill(r,x+25,TILE_Y+75,163*v->progress/100,4,2,INK);
    }
    mask(r,x+69,TILE_Y+18,name,fg);
    mask(r,x+69,TILE_Y+46,status,active?RGB(0x245350):SOFT);
}
static void slider(Row r,const View *v,bool audio) {
    int y=audio?AUDIO_Y:LIGHT_Y, n=audio?v->volume:v->light;
    uint32_t accent=audio?BLUE:MINT;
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
void render_row(const View *v,int y,uint32_t *pixels) {
    Row r={pixels,y};
    bar(r,0,WIDTH,BASE);
    if(y<TILE_Y) header(r,v);
    else if(y<TILE_Y+TILE_H) {
        tile(r,v,SOUND,v->volume?i_volume:i_mute,t_Sound,
             v->volume<0?s_na:v->volume?s_on:s_muted,v->volume>0);
        tile(r,v,DIM,i_dim,t_Dim,v->dim?s_on:s_off,v->dim);
        static Mask const times[TIMER_COUNT]={s_off,s_m5,s_m15,s_m30,s_m60,s_m120};
        tile(r,v,AWAKE,i_awake,t_Keep,times[v->timer],v->timer!=TIMER_OFF);
        tile(r,v,SLEEP,i_sleep,t_Sleep,s_standby,false);
        tile(r,v,FLIGHT,i_plane,t_Airplane,v->flight<0?s_na:v->flight?s_on:s_off,v->flight==1);
        tile(r,v,BLUETOOTH,i_bluetooth,t_Bluetooth,
             v->flight<0 || v->bluetooth<0?s_na:v->flight?s_air:v->bluetooth?s_on:s_off,
             v->bluetooth==1 && v->flight==0);
        tile(r,v,REBOOT,i_reboot,t_Reboot,s_restart,false);
        tile(r,v,OFF,i_off,t_Power,s_shutdown,false);
    } else if(y<201) {
        pill(r,464,180,8,8,4,CARD);
        pill(r,488,180,8,8,4,CARD);
        pill(r,460+24*v->offset/WIDTH,180,16,8,4,MINT);
    } else if(y<325) slider(r,v,y>255);
    else pill(r,432,340,96,7,3,SOFT);
}

void scaled_row(const View *v,unsigned i,unsigned w,unsigned h,uint32_t *row) {
    int y=PANEL-v->reveal+(int)(i*HEIGHT/h);
    render_row(v,y,row);
    if(w<WIDTH) {
        unsigned stride=(WIDTH<<16)/w;
        for(unsigned j=0;j<w;j++) row[j]=row[(j*stride)>>16];
    }
}
