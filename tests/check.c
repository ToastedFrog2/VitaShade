#include "shade.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

static Shade s;
static uint32_t ms=0;
static void touch(int n,int x,int y) { step(&s,ms+=17,n,7,x,y); }
static void up(void) { touch(0,0,0); }
static void settle(void) { for(int i=0;i<15;i++) up(); }
static void tap(int x,int y) { touch(1,x,y); up(); }
static void pull(int x,int y) { touch(1,x,5); touch(1,x,y); up(); settle(); }
static void check(void) {
    init_shade(&s); s.v.volume=18; s.v.ceiling=30;
    touch(1,100,EDGE+1); touch(1,100,240); assert(!captures(&s)); up();
    touch(1,100,2); touch(1,160,8); touch(1,160,200); up();
    assert(s.mode==IDLE);
    touch(1,100,1); ms+=700; touch(1,100,200); up(); assert(s.mode==IDLE);
    pull(900,60); assert(!captures(&s));
    touch(1,450,54); touch(1,500,193); settle(); assert(s.mode==OPEN);
    tap(800,430); settle(); assert(!captures(&s));
    touch(1,400,3); touch(1,400,120); assert(s.v.reveal==117 && captures(&s));
    touch(2,400,123); settle(); assert(!captures(&s));
    touch(1,200,2); touch(1,200,150);
    step(&s,ms+=17,1,3,200,160); settle(); assert(!captures(&s));
    pull(855,120); assert(s.mode==OPEN && !s.v.confirm && s.v.reveal==PANEL);
    tap(105,100); assert(s.v.volume==0 && s.save_volume);
    tap(105,100); assert(s.v.volume==18);
    tap(305,109); assert(s.v.dim && s.v.light==8);
    tap(305,109); assert(!s.v.dim && s.v.light==50);
    touch(1,400,LIGHT_Y); touch(1,958,LIGHT_Y); up();
    assert(s.v.light==100 && s.save_light);
    touch(1,SLIDER_X,LIGHT_Y); up(); assert(s.v.light==1);
    s.v.ceiling=21; tap(SLIDER_END,AUDIO_Y); assert(s.v.volume==21);
    s.v.volume=-1; tap(105,100); assert(s.v.volume==-1);
    tap(563,121); assert(s.v.timer);
    tap(850,127); assert(s.v.confirm && !s.power);
    ms+=CONFIRM_MS+1; up(); assert(!s.v.confirm);
    tap(850,127); tap(305,110); assert(!s.v.confirm && !s.power);
    touch(1,480,347); touch(1,480,315); settle(); assert(s.mode==OPEN);
    touch(1,480,347); touch(1,480,220); settle(); assert(!captures(&s));
    pull(1,450); tap(600,500); settle(); assert(!captures(&s));
    pull(959,190); tap(893,48); settle(); assert(!captures(&s));
    pull(70,180); ms+=20200; settle(); assert(!captures(&s));
    ms+=900000; up(); assert(!s.v.timer);
    ms=0xffffff80u; pull(150,180); assert(s.mode==OPEN);
    tap(850,127); tap(850,127); settle(); assert(s.power && !captures(&s));

    assert(s.power==SLEEP);
    s.power=NONE;
    pull(470,220);
    s.v.timer=TIMER_OFF;
    for(int i=1;i<=TIMER_COUNT;i++) {
        tap(539,115);
        assert(s.v.timer==i%TIMER_COUNT);
    }
    const uint32_t durations[]={5,15,30,60,120};
    for(int i=0;i<5;i++) {
        s.v.timer=i+1; s.started=ms;
        ms+=60000*durations[i]-18; up(); assert(s.v.timer==i+1);
        up(); assert(s.v.timer==0); settle();
    }
    pull(500,240); tap(600,100); assert(s.v.timer==1);
    touch(1,600,100); ms+=660; up(); assert(!s.v.timer);
    touch(1,820,125); touch(1,780,120); settle();
    assert(!s.page && !s.v.confirm && !s.power);
    touch(1,820,125); touch(1,280,120); assert(s.v.offset==540);
    touch(2,250,120); settle(); assert(!s.page && !s.v.offset);
    touch(1,820,125); touch(1,280,120); settle();
    assert(s.page && s.v.offset==WIDTH && !s.v.confirm && !s.power);
    tap(125,120); tap(325,120); assert(!s.radio);
    s.v.flight=0; s.v.bluetooth=1;
    tap(125,120); assert(s.v.confirm==FLIGHT && !s.radio);
    tap(125,120); assert(s.radio==FLIGHT); s.radio=NONE;
    s.v.flight=1; tap(375,120); assert(!s.radio);
    s.v.flight=0; tap(375,120); assert(s.radio==BLUETOOTH); s.radio=NONE;
    touch(1,620,AUDIO_Y); touch(1,250,AUDIO_Y); settle(); assert(s.page);
    tap(785,120); assert(s.v.confirm==OFF);
    tap(570,120); assert(s.v.confirm==REBOOT && !s.power);
    tap(570,120); assert(!s.power && !s.v.confirm);
    tap(570,120); touch(1,570,120); touch(1,780,127); settle();
    assert(!s.page && !s.power && !s.v.confirm && !s.v.offset);
    for(int power=REBOOT;power<=OFF;power++) {
        touch(1,615,125); touch(1,220,125); settle();
        int x=power==REBOOT?540:800;
        tap(x,115); ms+=CONFIRM_MS; up(); assert(!s.v.confirm);
        tap(x,115); touch(1,x,115); ms+=HOLD_MS; touch(1,x,115);
        assert(s.v.progress==100 && !s.power);
        touch(2,x,115); settle(); assert(!s.power && !s.v.confirm);
        tap(x,115); touch(1,x,115); ms+=HOLD_MS; touch(1,x,115); settle();
        assert(s.power==power && !captures(&s));
        s.power=NONE;
        pull(430,240); assert(!s.page && s.mode==OPEN);
    }
    tap(897,45); settle();
    /* Exercise every scanline with canaries, including unavailable readings. */
    uint32_t buf[WIDTH+2]={0};
    for(int i=-1;i<=100;i++) {
        s.v.battery=i; s.v.volume=limit(i,-1,30); s.v.light=limit(i,1,100);
        s.v.minutes=i<0?-1:i*14;
        s.v.pressed=i%13; s.v.timer=(i+1)%TIMER_COUNT;
        s.v.offset=limit(i*12,0,WIDTH);
        s.v.confirm=(i+1)%9; s.v.progress=limit(i,0,100);
        for(int j=0;j<PANEL;j++) {
            render_row(&s.v,j,buf+1);
            assert(buf[0]==0 && buf[WIDTH+1]==0);
            for(int x=1;x<=WIDTH;x++) assert((buf[x]>>24)==255);
        }
    }
    unsigned sizes[][2]={{960,544},{720,408},{640,368},{480,272},{320,180}};
    uint32_t original[WIDTH];
    for(int k=0;k<5;k++) {
        unsigned w=sizes[k][0],h=sizes[k][1];
        s.v.offset=(WIDTH*k)/4;
        for(s.v.reveal=1;s.v.reveal<=PANEL;s.v.reveal+=1) {
            unsigned rows=s.v.reveal*h/HEIGHT;
            if(!rows) continue;
            unsigned i=(s.v.reveal==PANEL)?0:(rows-1)/2;
            scaled_row(&s.v,i,w,h,buf+1);
            render_row(&s.v,PANEL-s.v.reveal+i*HEIGHT/h,original);
            for(unsigned j=0;j<w;j++)
                assert(buf[j+1]==original[(j*((WIDTH<<16)/w))>>16]);
            assert(buf[0]==0 && buf[WIDTH+1]==0);
        }
    }
    for(int dx=0;dx<=WIDTH;dx++) {
        s.v.offset=dx;
        for(int y=TILE_Y;y<TILE_Y+TILE_H;y++) {
            render_row(&s.v,y,buf+1);
            assert(!buf[0] && !buf[WIDTH+1]);
        }
    }
    s.v.reveal=0;
    for(int i=0;i<150000;i++) {
        touch(rand()%5==0?2:rand()%2,rand()%960,rand()%544);
        assert(s.v.offset>=0 && s.v.offset<=WIDTH);
        assert(s.v.reveal>=0 && s.v.reveal<=PANEL);
        assert(s.v.light>0 && s.v.light<=100);
        assert(s.v.volume>=-1 && s.v.volume<=30);
    }
    puts("PASS: paging, power confirmation, radio requests, timers, gestures, all tile offsets, 5 resolutions, 150,000 random samples");
}
static void capture(void) {
    uint32_t row[WIDTH];
    printf("%d\n",s.v.reveal);
    for(int i=PANEL-s.v.reveal;i<PANEL;i++) {
        render_row(&s.v,i,row);
        fwrite(row,sizeof row,1,stdout);
    }
}
static void demo(void) {
    init_shade(&s); s.v.light=65; s.v.volume=12; s.v.ceiling=30;
    s.v.battery=87; s.v.minutes=18*60+42;
    touch(1,490,5); capture();
    for(int y=20;y<260;y+=21) { touch(1,490,y); capture(); }
    for(int i=0;i<10;i++) { up(); capture(); }
    s.v.flight=0; s.v.bluetooth=1;
    tap(580,120); capture();
    tap(580,120); capture();
    tap(580,120); capture();
    for(int x=800;x>=150;x-=50) { touch(1,x,120); capture(); }
    for(int i=0;i<10;i++) { up(); capture(); }
    for(int x=170;x<=810;x+=50) { touch(1,x,120); capture(); }
    for(int i=0;i<10;i++) { up(); capture(); }
    for(int x=607;x<=756;x+=12) { touch(1,x,LIGHT_Y); capture(); }
    up(); capture();
    for(int y=345;y>170;y-=21) { touch(1,490,y); capture(); }
    for(int i=0;i<11;i++) { up(); capture(); }
}
int main(int argc,char **argv) {
    (void)argv;
    if(argc>1) demo(); else check();
}
