#include "shade.h"
#include "audio_sync.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

static Shade s;
static uint32_t ms=0;
static void touch(int n,int x,int y) { step(&s,ms+=17,n,7,x,y,false); }
static void up(void) { touch(0,0,0); }
static void settle(void) { for(int i=0;i<15;i++) up(); }
static void tap(int x,int y) { touch(1,x,y); up(); }
static void pull(int x,int y) { touch(1,x,5); touch(1,x,y); up(); settle(); }
static void go_page(int n) {
    for(int k=0;k<PAGES && s.page!=n;k++) {
        int x=s.page<n?810:180;
        touch(1,x,122); touch(1,960-x,122); settle();
    }
    assert(s.page==n && s.mode==OPEN);
}
static uint32_t canvas[WIDTH*PANEL];
static void verify_cache(PanelCache *cache,const View *v,int expected) {
    int updated=refresh_panel(cache,v,canvas);
    assert(updated==expected);
    uint32_t row[WIDTH];
    for(int y=0;y<PANEL;y++) {
        render_row(v,y,row);
        for(int x=0;x<WIDTH;x++) assert(row[x]==canvas[y*WIDTH+x]);
    }
}
static void check_cache(void) {
    Shade sample={0};
    init_shade(&sample);
    View *v=&sample.v;
    PanelCache cache={0};
    v->reveal=PANEL;
    verify_cache(&cache,v,PANEL);
    v->reveal=300; v->fps=55;
    verify_cache(&cache,v,0);
    v->minutes=132; v->rx=330; v->battery=30;
    verify_cache(&cache,v,TILE_Y);
    for(int i=1;i<=TILES;i++) {
        v->pressed=i; verify_cache(&cache,v,TILE_H);
        v->pressed=NONE; verify_cache(&cache,v,TILE_H);
    }
    v->detail=PROFILE; verify_cache(&cache,v,PANEL);
    v->pressed=BACK; verify_cache(&cache,v,PANEL);
    v->detail=0; v->pressed=0; verify_cache(&cache,v,PANEL);
    v->offset=WIDTH; verify_cache(&cache,v,201-TILE_Y);
    v->light=82; verify_cache(&cache,v,55);
    v->volume=13; verify_cache(&cache,v,PANEL);
    v->volume=18; verify_cache(&cache,v,69);
    v->volume=0; verify_cache(&cache,v,PANEL);
    v->pressed=REBOOT; verify_cache(&cache,v,TILE_H);
    for(int i=0;i<TILES;i++) v->draft[i]=v->prefs.order[i];
    v->pressed=NONE; v->picked=-1; v->detail=EDIT;
    verify_cache(&cache,v,PANEL);
    v->picked=5; verify_cache(&cache,v,PANEL);
    v->offset+=100; verify_cache(&cache,v,201-TILE_Y);
    v->draft[5]=WIFI; v->draft[3]=BLUETOOTH; v->picked=-1;
    verify_cache(&cache,v,PANEL);
}
static int live[]={333,111,166,111}, writes, blocked;
static int read_clock(int d) { return live[d]; }
static int write_clock(int d,int n) {
    writes++;
    if(blocked) return -1;
    live[d]=n;
    return 0;
}
#include "clocks.h"
static void performance_checks(void) {
    assert(clock_hour(0)==12 && !clock_pm(0));
    assert(clock_hour(719)==11 && !clock_pm(719));
    assert(clock_hour(720)==12 && clock_pm(720));
    assert(clock_hour(1439)==11 && clock_pm(1439));
    assert(clock_hour(18*60+42)==6 && clock_pm(18*60+42));
    assert(clock_step(0,444,1,false)==444 && clock_step(0,444,1,true)==500);
    assert(clock_step(1,222,1,true)==222 && clock_step(2,111,1,true)==166);
    assert(clock_step(3,166,1,true)==166 && clock_step(3,83,-1,true)==83);
    init_shade(&s); pull(475,240); go_page(3);
    View *v=&s.v;
    v->allow_500=true;
    read_clocks(v);
    tap(115,123); assert(v->detail==PROFILE);
    tap(120,333); assert(v->detail==TUNE && v->pending_mhz==333);
    tap(568,255); tap(568,255); assert(v->pending_mhz==500 && !s.action);
    tap(811,260); assert(v->confirm==FOURTH && !s.action);
    ms+=4100; up(); assert(!v->confirm && !s.action);
    tap(810,260); tap(810,260); assert(s.action==TUNE && writes==0);
    profile(v,true); s.action=NONE;
    assert(live[0]==500 && v->profile==CUSTOM_MODE);
    for(int k=1;k<4;k++) {
        tap(120+225*k,160); assert(v->domain==k);
        tap(570,260); tap(810,260); assert(s.action==TUNE);
        profile(v,true); s.action=NONE;
        assert(v->clock_status==CLOCK_OK && v->clocks[k]==v->pending_mhz);
    }
    tap(340,160); tap(115,335); assert(s.action==RESET_CLOCK);
    blocked=1; reset_selected(v); s.action=NONE; blocked=0;
    assert(v->clock_status==CLOCK_REJECTED && live[1]==166);
    tap(115,335); reset_selected(v); s.action=NONE;
    assert(v->clock_status==CLOCK_RESTORED && v->pending_mhz==111);
    assert(live[0]==500 && live[1]==111 && live[2]==222 && live[3]==166);
    int before=writes;
    tap(570,260); tap(115,335); reset_selected(v); s.action=NONE;
    assert(writes==before && v->pending_mhz==111);
    live[2]=111; read_clocks(v); assert(v->clock_status==CLOCK_CHANGED);
    tap(810,330); assert(v->detail==PROFILE);
    tap(100,260); assert(s.action==PROFILE);
    profile(v,false); s.action=NONE;
    assert(live[0]==333 && live[1]==111 && live[2]==111 && live[3]==111 && v->profile==0);
    blocked=1; tap(810,260); profile(v,false); s.action=NONE;
    assert(v->clock_status==CLOCK_REJECTED && live[0]==333 && !v->profile);
    blocked=0; v->allow_500=false;
    assert(!change_clock(v,0,500) && !change_clock(v,3,444));
    tap(330,330); assert(v->detail==STATS);
    tap(110,260); assert(v->fps_on);
    sample_fps(&s,30); assert(!v->samples);
    tap(800,260); assert(v->detail==PROFILE);
    tap(800,330); tap(890,35); settle();
    sample_fps(&s,30); sample_fps(&s,60); sample_fps(&s,40);
    assert(v->fps_min==40 && v->fps_max==60 && v->fps_mean==50 && v->samples==2);
    pull(475,240); go_page(3); touch(1,335,118); ms+=610; up();
    assert(v->detail==STATS && v->fps_on);
    tap(335,260); assert(!v->samples);
    tap(810,260); assert(!v->detail);
    s=(Shade){0}; ms=0;
}
static void audio_checks(void) {
    AudioSync link={0};
    Shade ui={0};
    init_shade(&ui);
    View *v=&ui.v;
    PanelCache cache={0};
    v->minutes=719; v->reveal=PANEL;
    unsigned base=0xfffffe00u;
    const int good=(30<<6)|31;
    sync_audio(&link,&ui,base,0,false);
    assert(v->volume==-1 && v->minutes==719);
    sync_audio(&link,&ui,base,good,false);
    assert(v->volume==30 && !v->audio_offline);
    verify_cache(&cache,v,PANEL);
    sync_audio(&link,&ui,base+1201,0,false);
    sync_audio(&link,&ui,base+2300,21<<6,false);
    assert(v->volume==30 && v->ceiling==30 && v->minutes==719);
    verify_cache(&cache,v,0);
    v->minutes=720;
    sync_audio(&link,&ui,base+5999,0,false);
    assert(v->minutes==720 && !v->audio_offline);
    verify_cache(&cache,v,TILE_Y);
    sync_audio(&link,&ui,base+6000,0,false);
    assert(v->minutes==720 && v->volume==30 && v->audio_offline);
    verify_cache(&cache,v,PANEL);
    assert(canvas[AUDIO_Y*WIDTH+SLIDER_END-10]==0xfffff6f4u);
    ui.mode=OPEN;
    step(&ui,100,1,1,SLIDER_X,AUDIO_Y,false);
    step(&ui,117,0,1,0,0,false);
    assert(!ui.dirty_volume && !ui.save_volume);
    sync_audio(&link,&ui,base+6700,(21<<6)|1,false);
    assert(v->volume==0 && !v->audio_offline && v->ceiling==21);
    verify_cache(&cache,v,PANEL);
    v->volume=13;
    sync_audio(&link,&ui,base+6800,good,true);
    sync_audio(&link,&ui,base+6900,good|PRE_WRITE,false);
    assert(v->volume==13);
    sync_audio(&link,&ui,base+7000,(30<<6)|14,false);
    assert(v->volume==13);
    ui.target=AUDIO;
    sync_audio(&link,&ui,base+7100,good,false);
    assert(v->volume==13);
    ui.target=NONE;
    sync_audio(&link,&ui,base+7200,good,false);
    assert(v->volume==30);
    unsigned cmd=audio_command(base,0,true);
    assert(recent_command(cmd,base+35000)==(SAVE|1));
    assert(recent_command(cmd,base+COMMAND_US)==0);
    assert(recent_command(audio_command(base,30,false),base+200000)==31);
}
static int flight_mode,wlan_flag,bt_flag,wlan_power,bt_power,radio_block,requests;
static int sceRegMgrGetKeyInt(const char *section,const char *key,int *out) {
    (void)section;
    *out=key[0]=='f'?flight_mode:key[0]=='w'?wlan_flag:bt_flag;
    return 0;
}
static int sceRegMgrSetKeyInt(const char *section,const char *key,int value) {
    (void)section;
    if(key[0]=='w') wlan_flag=value;
    else bt_flag=value;
    return 0;
}
int sceWlanSetConfiguration(int enabled) {
    requests++;
    if(radio_block) return -1;
    wlan_power=enabled;
    return 0;
}
int sceBtSetConfiguration(int enabled) {
    requests++;
    if(radio_block) return -1;
    bt_power=enabled;
    return 0;
}
#include "radios.h"
static void radio_checks(void) {
    assert(set_radio(WIFI_ON)==0 && wlan_flag && wlan_power && !bt_flag && !bt_power);
    assert(set_radio(WIFI_ON)==0 && requests==1);
    assert(set_radio(BT_ON)==0 && bt_flag && bt_power && wlan_power);
    flight_mode=1;
    assert(set_radio(WIFI_OFF)<0 && set_radio(BT_OFF)<0 && requests==2);
    flight_mode=0; radio_block=1;
    assert(set_radio(WIFI_OFF)<0 && wlan_flag && wlan_power);
    assert(set_radio(BT_OFF)<0 && bt_flag && bt_power);
    radio_block=0;
    assert(set_radio(BT_OFF)==0 && !bt_flag && !bt_power && wlan_power);
    assert(set_radio(WIFI_OFF)==0 && !wlan_flag && !wlan_power);
    assert(set_radio(RELAUNCH)<0 && requests==6);
}
static void order_checks(void) {
    init_shade(&s);
    pull(450,240);
    s.v.prefs.accent=2;
    s.v.wifi=1; s.v.bluetooth=s.v.flight=0;
    tap(350,35); assert(s.v.detail==EDIT);
    tap(820,120); assert(s.v.picked==3 && !s.radio);
    go_page(1); tap(340,120);
    assert(s.v.draft[3]==BLUETOOTH && s.v.draft[5]==WIFI && !s.radio);
    tap(820,120); touch(1,820,120); ms+=1000; up();
    assert(!s.power && !s.v.confirm && s.v.picked==-1);
    tap(580,310);
    assert(!s.v.detail && !s.page && !s.save_prefs && s.v.prefs.order[3]==WIFI);
    tap(350,35); tap(820,120); go_page(1); tap(340,120); tap(810,310);
    assert(s.save_prefs && valid_prefs(&s.v.prefs) && !s.page);
    s.save_prefs=false;
    tap(820,120); assert(s.radio==BLUETOOTH); s.radio=NONE;
    go_page(1); tap(340,120); assert(s.radio==WIFI); s.radio=NONE;
    tap(350,35); tap(820,120); go_page(4); tap(820,120);
    assert(!s.action && !s.power && !s.v.confirm);
    tap(125,310); tap(110,30);
    assert(!s.save_prefs && s.v.prefs.order[3]==BLUETOOTH && s.page==1);
    tap(350,35); tap(125,310); ms+=21000; settle();
    assert(!s.save_prefs && s.v.prefs.order[3]==BLUETOOTH && s.mode==IDLE);
    pull(450,240); tap(350,35); tap(125,310); tap(810,310);
    assert(s.save_prefs && s.v.prefs.accent==2);
    for(int i=0;i<TILES;i++) assert(s.v.prefs.order[i]==i+1);
    /* Move Reboot onto page one. Editing it cannot request power, and
     * the saved slot still requires the full two-step confirmation. */
    tap(350,35); tap(120,120); go_page(1); tap(570,120);
    assert(!s.v.confirm && !s.power);
    tap(810,310); assert(s.v.prefs.order[0]==REBOOT && !s.page);
    tap(120,120); assert(s.v.confirm==REBOOT && !s.power);
    touch(1,120,120); ms+=HOLD_MS; touch(1,120,120);
    assert(s.v.progress==100 && !s.power);
    settle(); assert(s.power==REBOOT && s.mode==IDLE);
    s=(Shade){0}; ms=0;
}
static void check(void) {
    radio_checks();
    order_checks();
    audio_checks();
    performance_checks();
    check_cache();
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
    step(&s,ms+=17,1,3,200,160,false); settle(); assert(!captures(&s));
    pull(SYSTEM_CORNER_X-1,120); assert(s.mode==OPEN && !s.v.confirm && s.v.reveal==PANEL);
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
    s.v.wifi=1; s.v.flight=0;
    tap(850,127); assert(s.radio==WIFI && !s.power);
    s.radio=NONE; s.v.flight=1; tap(850,127); assert(!s.radio);
    s.v.flight=-1;
    ms+=CONFIRM_MS+1; up(); assert(!s.v.confirm);
    tap(850,127); tap(305,110); assert(!s.v.confirm && !s.power);
    touch(1,480,347); touch(1,480,315); settle(); assert(s.mode==OPEN);
    touch(1,480,347); touch(1,480,220); settle(); assert(!captures(&s));
    pull(1,450); tap(600,500); settle(); assert(!captures(&s));
    /* The first contact decides who owns the whole swipe. */
    for(int x=SYSTEM_CORNER_X;x<WIDTH;x++) {
        touch(1,x,EDGE); assert(s.mode==PASS && !captures(&s));
        touch(1,x,210); assert(!s.v.reveal && !captures(&s));
        up(); assert(s.mode==IDLE);
    }
    tap(919,20); assert(s.mode==IDLE && !captures(&s));
    touch(1,950,1); touch(1,780,40); touch(1,520,240);
    assert(s.mode==PASS && !captures(&s) && !s.v.reveal);
    up();
    /* In a game the right edge still works, and the close button always works. */
    step(&s,ms+=17,1,7,959,4,true);
    touch(1,959,190); up(); settle(); assert(s.mode==OPEN && captures(&s));
    tap(893,48); settle(); assert(!captures(&s));
    pull(70,180); ms+=20200; settle(); assert(!captures(&s));
    ms+=900000; up(); assert(!s.v.timer);
    ms=0xffffff80u; pull(150,180); assert(s.mode==OPEN);
    pull(450,155); assert(s.v.reveal==PANEL); go_page(4);
    tap(571,130); tap(571,130); settle(); assert(s.power && !captures(&s));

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
    for(int n=1;n<PAGES;n++) {
        touch(1,820,125); touch(1,280,120); settle(); assert(s.page==n);
    }
    touch(1,820,125); touch(1,280,120); settle(); assert(s.page==4);
    tap(100,120); assert(s.v.detail==BATTERY); tap(100,30);
    tap(300,120); assert(s.v.detail==STORAGE); tap(800,260);
    go_page(3);
    tap(320,125); assert(s.v.fps_on);
    tap(320,125); assert(!s.v.fps_on);
    tap(125,125); assert(s.v.detail==PROFILE);
    tap(810,260); assert(s.action==PROFILE && s.v.profile==3);
    s.action=NONE;
    tap(815,332); assert(!s.v.detail && s.page==3 && !s.action && s.v.profile==3);
    tap(125,125); tap(100,30); assert(!s.v.detail && s.page==3);
    tap(820,125); assert(s.v.detail==TOUCHPAD);
    tap(350,260); assert(s.v.rear_locked && s.v.seconds==300);
    tap(100,260); assert(!s.v.rear_locked && !s.v.seconds);
    tap(350,260); tap(810,260); assert(!s.v.detail && s.v.rear_locked);
    tap(890,40); settle(); assert(s.v.rear_locked && !captures(&s));
    pull(490,190); assert(s.mode==OPEN && s.v.rear_locked);
    ms+=300000; settle(); assert(!s.v.rear_locked && !captures(&s));
    pull(480,190);
    touch(1,810,120); ms+=610; up(); assert(s.v.detail==NETWORK); tap(110,37);
    go_page(1);
    touch(1,340,120); ms+=610; up(); assert(s.v.detail==DEVICES); tap(110,37);
    go_page(2);
    s.v.ftp=s.v.ssh=1;
    for(int i=0;i<2;i++) {
        tap(570+225*i,120); assert(s.v.detail==FTP+i);
        s.action=NONE; tap(100,260); assert(!s.action);
        tap(100,260); assert(s.action==FTP+i); tap(100,30);
    }
    Preferences saved=s.v.prefs;
    saved.order[0]=DEVICES; saved.order[9]=SOUND;
    assert(valid_prefs(&saved));
    saved.order[1]=SOUND; assert(!valid_prefs(&saved));
    tap(260,30); assert(s.v.detail==STYLE);
    tap(115,265); tap(311,265); tap(521,265);
    assert(s.v.prefs.accent==1 && s.v.prefs.shape==1 && s.v.prefs.opacity==1);
    tap(100,30);
    assert(s.v.reveal==PANEL);
    tap(897,45); settle();
    /* A normal Settings tap can never request a shell restart. */
    s.action=NONE;
    pull(480,190); go_page(4);
    tap(820,122); settle(); assert(s.action==SETTINGS && !captures(&s));
    s.action=NONE;
    pull(480,190); go_page(4);
    touch(1,820,122); ms+=600; up(); assert(s.v.detail==SETTINGS && !s.action);
    tap(110,265); assert(!s.action); ms+=CONFIRM_MS; up(); assert(!s.v.confirm);
    tap(110,265); tap(110,265); settle(); assert(s.action==SHELL && !captures(&s));
    s.action=NONE;
    pull(480,190); go_page(3);
    tap(580,118); settle(); assert(s.action==SHOT && !captures(&s));
    s.action=NONE;
    /* Exercise every scanline with canaries, including unavailable readings. */
    uint32_t buf[WIDTH+2]={0};
    for(int d=0;d<=STATS;d++) {
        s.v.detail=d;
        for(int j=0;j<HEIGHT;j++) {
            render_row(&s.v,j,buf+1);
            assert(!buf[0] && !buf[WIDTH+1]);
        }
    }
    s.v.detail=0;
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
    for(int dx=0;dx<=(PAGES-1)*WIDTH;dx++) {
        s.v.offset=dx;
        for(int y=TILE_Y;y<TILE_Y+TILE_H;y++) {
            render_row(&s.v,y,buf+1);
            assert(!buf[0] && !buf[WIDTH+1]);
        }
    }
    s.v.reveal=0;
    for(int i=0;i<150000;i++) {
        touch(rand()%5==0?2:rand()%2,rand()%960,rand()%544);
        assert(s.v.offset>=0 && s.v.offset<=(PAGES-1)*WIDTH);
        assert(s.v.reveal>=0 && s.v.reveal<=PANEL);
        assert(s.v.light>0 && s.v.light<=100);
        assert(s.v.volume>=-1 && s.v.volume<=30);
    }
    puts("PASS: tile swaps, cancellation, clock resets, audio dropout, reconnect, stale command expiry, 12h clock, clock limits, restore, overrides, FPS stats, pixel cache, CPU Back, five pages, system corner, game swipes, rear lock, service confirmation, themes, power confirmation, radio requests, timers, gestures, all tile offsets, 5 resolutions, 150,000 random samples");
}
/* Drive the real gesture recognizer with sample settings for the README. */
static void show(int duration,int tag) {
    uint32_t row[WIDTH];
    printf("%d %d %d\n",s.v.reveal,duration,tag);
    for(int i=PANEL-s.v.reveal;i<PANEL;i++) {
        render_row(&s.v,i,row);
        fwrite(row,sizeof row,1,stdout);
    }
}
static void click(int x,int y,int hold) {
    touch(1,x,y); show(100,0); up(); show(hold,0);
}
static void next_page(int page,int delay) {
    for(int x=840;x>=120;x-=80) { touch(1,x,123); show(30,0); }
    for(int i=0;i<10 && s.mode!=OPEN;i++) { up(); show(20,0); }
    settle(); assert(s.page==page);
    show(delay,page==1?2:0);
}
static void demo(void) {
    init_shade(&s); s.v.light=65; s.v.volume=12; s.v.ceiling=30;
    s.v.wifi=s.v.ftp=s.v.ssh=1; s.v.rx=128; s.v.tx=28; s.v.remaining=253;
    s.v.ip=0x0a0200c0; s.v.battery=87; s.v.minutes=18*60+42;
    s.v.flight=0; s.v.bluetooth=1; s.v.clocks[0]=333; s.v.clocks[1]=166; s.v.clocks[2]=166; s.v.clocks[3]=111; s.v.allow_500=true;
    s.v.health=94; s.v.cycles=125; s.v.capacity=2070; s.v.voltage=4025; s.v.temp=28;
    touch(1,490,5); show(450,0);
    for(int y=20;y<300;y+=28) { touch(1,490,y); show(30,0); }
    for(int i=0;i<10;i++) { up(); show(20,0); }
    show(1150,1);
    click(590,120,220); click(590,120,220); click(590,120,470);
    for(int x=615;x<=741;x+=14) { touch(1,x,LIGHT_Y); show(30,0); }
    up(); show(370,0);
    next_page(1,850);
    next_page(2,950);
    click(126,123,1240); click(813,252,310);
    next_page(3,840);
    click(132,120,1510);
    click(143,331,680); click(575,261,540); click(575,261,860);
    click(810,261,1200);
    assert(s.v.pending_mhz==500 && s.v.confirm==FOURTH && !s.action);
    click(345,162,740); click(575,261,920); click(807,331,480);
    assert(s.v.detail==PROFILE && !s.v.confirm && !s.action);
    s.v.fps_on=true;
    s.v.fps=59; s.v.fps_mean=58; s.v.fps_max=60; s.v.fps_min=54; s.v.samples=38;
    click(327,331,1640); click(815,261,520); click(812,332,460);
    next_page(4,790);
    click(124,123,1450); click(803,257,450);
    click(305,35,730); click(139,260,380); click(345,260,410);
    click(103,35,780);
    for(int x=464;x<=620;x+=13) { touch(1,x,AUDIO_Y); show(30,0); }
    up(); show(530,0);
    for(int y=345;y>100;y-=23) { touch(1,490,y); show(30,0); }
    for(int i=0;i<11;i++) { up(); show(20,0); }
}
int main(int argc,char **argv) {
    (void)argv;
    if(argc>1) demo(); else check();
}
