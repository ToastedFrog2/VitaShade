#include "shade.h"
#include "audio_sync.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static Shade s;
static uint32_t ms=0;
static void touch(int n,int x,int y) { step(&s,ms+=17,n,7,x,y,false); }
static void up(void) { touch(0,0,0); }
static void settle(void) { for(int i=0;i<15;i++) up(); }
static void tap(int x,int y) { touch(1,x,y); up(); }
static void pull(int x,int y) { touch(1,x,5); touch(1,x,y); up(); settle(); }
static void go_page(int n) {
    for(int k=0;k<PAGES && s.page!=n;k++) {
        int x=s.page<n?450:90;
        touch(1,x,224); touch(1,540-x,224); settle();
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
    for(int i=0;i<TILES;i++) {
        int id=v->prefs.order[i];
        int rows=i<4?TILE_Y-PIN_Y:TILE_H;
        v->pressed=id; verify_cache(&cache,v,rows);
        v->progress=43; verify_cache(&cache,v,rows);
        v->progress=0;
        v->pressed=NONE; verify_cache(&cache,v,rows);
    }
    v->allow_500=true; verify_cache(&cache,v,PANEL);
    v->minutes=719; verify_cache(&cache,v,PIN_Y);
    v->clocks[0]=333; verify_cache(&cache,v,TILE_Y-PIN_Y);
    v->detail=PROFILE; verify_cache(&cache,v,PANEL);
    v->pressed=BACK; verify_cache(&cache,v,PANEL);
    v->detail=0; v->pressed=0; verify_cache(&cache,v,PANEL);
    v->offset=PAGE_W; verify_cache(&cache,v,TILE_H);
    v->light=82; verify_cache(&cache,v,TILE_H);
    v->volume=13; verify_cache(&cache,v,PANEL);
    v->volume=18; verify_cache(&cache,v,TILE_H);
    v->volume=0; verify_cache(&cache,v,PANEL);
    v->pressed=REBOOT; verify_cache(&cache,v,TILE_H);
    for(int i=0;i<TILES;i++) v->draft[i]=v->prefs.order[i];
    v->pressed=NONE; v->picked=-1; v->detail=EDIT;
    verify_cache(&cache,v,PANEL);
    v->picked=5; verify_cache(&cache,v,PANEL);
    v->offset+=100; verify_cache(&cache,v,TILE_H);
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
    init_shade(&s); pull(475,240);
    View *v=&s.v;
    v->allow_500=true;
    read_clocks(v);
    tap(596,110); assert(v->detail==PROFILE);
    tap(238,140); assert(v->detail==TUNE && v->pending_mhz==333);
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
    tap(480,303); assert(s.action==PROFILE);
    profile(v,false); s.action=NONE;
    assert(live[0]==333 && live[1]==111 && live[2]==111 && live[3]==111 && v->profile==0);
    blocked=1; tap(698,238); profile(v,false); s.action=NONE;
    assert(v->clock_status==CLOCK_REJECTED && live[0]==333 && !v->profile);
    blocked=0; v->allow_500=false;
    assert(!change_clock(v,0,500) && !change_clock(v,3,444));
    tap(680,66); assert(v->detail==STATS);
    tap(110,260); assert(v->fps_on);
    sample_fps(&s,30); assert(!v->samples);
    tap(800,260); assert(v->detail==PROFILE);
    tap(784,66); tap(810,450); settle();
    sample_fps(&s,30); sample_fps(&s,60); sample_fps(&s,40);
    assert(v->fps_min==40 && v->fps_max==60 && v->fps_mean==50 && v->samples==2);
    pull(475,240); touch(1,442,224); ms+=610; up();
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
    verify_cache(&cache,v,PIN_Y);
    uint32_t online=canvas[AUDIO_Y*WIDTH+SLIDER_END-10];
    sync_audio(&link,&ui,base+6000,0,false);
    assert(v->minutes==720 && v->volume==30 && v->audio_offline);
    verify_cache(&cache,v,PANEL);
    assert(canvas[AUDIO_Y*WIDTH+SLIDER_END-10]!=online);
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
static void wifi_sync_checks(void) {
    init_shade(&s);
    View *v=&s.v;
    pull(450,230);
    v->flight=0;
    assert(!strcmp(wifi_status(v),"Unavailable"));
    assert(set_radio(WIFI_ON)==0);
    v->wifi=wlan_flag; v->ip=0x0a0200c0;
    assert(!strcmp(wifi_status(v),"Connected"));
    tap(120,110); assert(s.radio==WIFI); s.radio=NONE;
    v->wifi_pending=true;
    tap(120,110); assert(!s.radio && !wifi_is_on(v));
    go_page(1); tap(94,224);
    assert(v->detail==NETWORK && !strcmp(wifi_status(v),"Updating..."));
    tap(130,260); assert(!s.radio);
    assert(set_radio(WIFI_OFF)==0);
    v->wifi=wlan_flag; v->wifi_pending=false;
    assert(!strcmp(wifi_status(v),"Off") && !wlan_power);
    /* An address from a previous service tick cannot make Off look connected. */
    assert(v->ip && !wifi_is_on(v));
    tap(130,260); assert(s.radio==WIFI); s.radio=NONE;
    v->wifi_pending=true; v->ip=0;
    tap(810,260); tap(120,110); assert(!s.radio && !v->detail);
    assert(set_radio(WIFI_ON)==0);
    v->wifi=wlan_flag; v->wifi_pending=false;
    assert(!strcmp(wifi_status(v),"On") && wlan_power);
    v->ip=0x0a0200c0;
    tap(94,224); assert(v->detail==NETWORK && !strcmp(wifi_status(v),"Connected"));
    v->flight=1; tap(130,260);
    assert(!s.radio && !wifi_is_on(v) && !wifi_can_toggle(v));
    flight_mode=0; assert(set_radio(WIFI_OFF)==0);
    s=(Shade){0}; ms=0;
}
static void order_checks(void) {
    init_shade(&s);
    pull(450,240);
    s.v.prefs.accent=2;
    s.v.wifi=1; s.v.bluetooth=s.v.flight=0;
    Preferences initial=s.v.prefs;
    assert(valid_prefs(&initial));
    s.previous.version=1;
    for(int i=0;i<TILES;i++) s.previous.order[i]=i+1;
    assert(valid_prefs(&s.previous));
    s.v.has_legacy=true;
    tap(825,34); assert(s.v.detail==EDIT);
    tap(120,110); assert(s.v.picked==0 && !s.radio);
    go_page(1); tap(210,224);
    assert(s.v.draft[0]==DEVICES && s.v.draft[9]==WIFI && !s.radio);
    tap(820,120); touch(1,820,120); ms+=1000; up();
    assert(!s.power && !s.v.confirm && s.v.picked==-1);
    tap(100,30);
    assert(!s.v.detail && !s.page && !s.save_prefs && s.v.prefs.order[0]==WIFI);
    tap(825,34); tap(120,110); go_page(1); tap(210,224); tap(865,30);
    assert(s.save_prefs && valid_prefs(&s.v.prefs) && !s.page);
    s.save_prefs=false;
    tap(120,110); assert(s.v.detail==DEVICES); tap(110,35);
    go_page(1); tap(210,224); assert(s.radio==WIFI); s.radio=NONE;
    tap(825,34); tap(120,110); go_page(3); tap(442,224);
    assert(!s.action && !s.power && !s.v.confirm);
    tap(630,288); tap(110,30);
    assert(!s.save_prefs && s.v.prefs.order[0]==DEVICES && s.page==1);
    tap(825,34); tap(630,288); ms+=21000; settle();
    assert(!s.save_prefs && s.v.prefs.order[0]==DEVICES && s.mode==IDLE);
    pull(450,240); tap(825,34); tap(825,288); tap(865,30);
    assert(s.save_prefs && valid_prefs(&s.v.prefs) && s.v.prefs.version==2);
    for(int i=0;i<TILES;i++) assert(s.v.prefs.order[i]==i+1);
    tap(825,34); tap(630,288); tap(865,30);
    assert(s.save_prefs && s.v.prefs.accent==2);
    for(int i=0;i<TILES;i++) assert(s.v.prefs.order[i]==initial.order[i]);
    /* Moving a power control must not bypass confirmation. */
    tap(825,34); tap(120,120); go_page(3); tap(326,224);
    assert(!s.v.confirm && !s.power);
    tap(865,30); assert(s.v.prefs.order[0]==REBOOT && !s.page);
    tap(120,120); assert(s.v.confirm==REBOOT && !s.power);
    touch(1,120,120); ms+=HOLD_MS; touch(1,120,120);
    assert(s.v.progress==100 && !s.power);
    settle(); assert(s.power==REBOOT && s.mode==IDLE);
    s=(Shade){0}; ms=0;
}
static void hold_checks(void) {
    init_shade(&s); pull(480,200);
    s.v.wifi=s.v.bluetooth=1; s.v.flight=0;
    int menus[][4]={
        {0,120,110,WIFI_LIST}, {0,350,110,DEVICES}, {0,442,224,STATS},
        {0,TOGGLE_X,LIGHT_Y,STYLE},{1,442,224,SETTINGS}
    };
    for(int i=0;i<5;i++) {
        int x=menus[i][1],y=menus[i][2];
        go_page(menus[i][0]); touch(1,x,y);
        step(&s,ms+=MENU_HOLD_MS-1,1,7,x,y,false);
        assert(!s.v.detail && s.mode==PRESS && s.v.progress==99);
        step(&s,++ms,1,7,x,y,false);
        assert(s.v.detail==menus[i][3] && s.mode==WAIT_UP && !s.v.progress);
        assert(!s.v.pressed && !s.radio && !s.action);
        touch(1,110,260); ms+=1100; touch(1,110,260); up();
        assert(s.mode==OPEN && !s.v.confirm && !s.v.dim && !s.v.fps_on);
        assert(!s.radio && !s.action && s.v.detail==menus[i][3]);
        s.wifi_request=0; tap(100,30);
    }
    touch(1,120,110); ms+=560; touch(1,200,110); up();
    assert(!s.v.detail && !s.radio);
    touch(1,350,110); ms+=560; touch(2,350,110); up();
    assert(!s.v.detail && !s.radio);
    s=(Shade){0}; ms=0;
}
static void dismissal_checks(void) {
    init_shade(&s);
    s.v.wifi=1; s.v.flight=0; s.v.volume=17; s.v.ceiling=30;
    pull(480,240);
    touch(1,480,520); touch(1,482,494);
    assert(s.mode==LIFT && s.v.reveal==PANEL-26);
    touch(1,482,451); assert(s.v.reveal==PANEL-69);
    touch(1,482,508); settle(); assert(s.mode==OPEN && s.v.reveal==PANEL);
    touch(1,400,510); touch(1,90,495); settle();
    assert(s.mode==OPEN && !s.page && !s.v.offset);
    touch(1,680,490); touch(1,680,300); touch(2,680,240); settle();
    assert(s.mode==OPEN && !s.dirty_volume && !s.dirty_light);
    tap(480,520); settle(); assert(s.mode==IDLE);
    /* Even the longest pull cannot move the panel above its closed position. */
    pull(480,240);
    touch(1,680,HEIGHT-1); touch(1,680,0);
    assert(s.mode==LIFT && !s.v.reveal);
    settle(); assert(!captures(&s) && !s.dirty_volume && !s.dirty_light);
    const int starts[][3]={
        {480,520,NONE}, {40,PANEL,NONE}, {920,HEIGHT-1,MUSIC},
        {120,110,NONE}, {442,224,NONE}, {480,347,NONE}, {915,51,NONE},
        {700,LIGHT_Y,NONE}, {700,AUDIO_Y,NONE}, {TOGGLE_X,AUDIO_Y,NONE},
        {100,260,NETWORK}, {200,220,EDIT}, {480,180,POWER_MENU}
    };
    for(unsigned i=0;i<sizeof starts/sizeof *starts;i++) {
        pull(480,240);
        s.v.detail=starts[i][2];
        int x=starts[i][0],y=starts[i][1];
        touch(1,x,y); touch(1,x+4,y-39); settle();
        assert(s.mode==OPEN && s.v.reveal==PANEL && s.v.detail==starts[i][2]);
        touch(1,x,y); touch(1,x-6,y-18); touch(1,x-13,y-40); settle();
        assert(s.mode==IDLE && !captures(&s) && !s.v.reveal);
        assert(!s.action && !s.radio && !s.power && !s.v.confirm && !s.v.fps_on);
        assert(s.v.light==50 && s.v.volume==17 && !s.save_volume && !s.dirty_volume);
        assert(!s.save_light && !s.dirty_light && !s.save_prefs);
    }
    pull(480,240);
    touch(1,442,224); touch(1,416,214); touch(1,352,90); settle();
    assert(s.mode==OPEN && s.page==1 && !s.v.fps_on);
    touch(1,100,224); touch(1,111,175); touch(1,182,151); settle();
    assert(s.mode==OPEN && !s.page && s.v.reveal==PANEL);
    touch(1,680,AUDIO_Y); touch(1,705,AUDIO_Y-2); touch(1,SLIDER_END,AUDIO_Y-95); settle();
    assert(s.mode==OPEN && s.v.volume==30 && s.save_volume);
    touch(1,210,224); touch(1,210,155); touch(1,210,215); settle();
    assert(s.mode==OPEN && !s.v.timer);
    s=(Shade){0}; ms=0;
}
static void swipe_and_music_checks(void) {
    init_shade(&s); pull(480,240);
    assert(s.v.prefs.order[17]==40 && MUSIC==40 && valid_prefs(&s.v.prefs));
    touch(1,442,224); ms+=258; touch(1,442,224);
    assert(s.v.progress==50);
    touch(1,437,203); touch(1,370,161); touch(1,120,140); settle();
    assert(s.mode==OPEN && s.page==1 && !s.v.progress && !s.v.detail && !s.v.fps_on);
    touch(1,90,224); touch(1,93,176); touch(1,360,134); settle();
    assert(s.mode==OPEN && s.page==0 && !s.v.confirm);
    touch(1,210,224); touch(1,210,121); settle();
    assert(s.mode==IDLE && !s.v.timer);
    pull(480,240);
    touch(1,210,224); ms+=308; touch(1,210,224);
    assert(s.v.progress==50); touch(2,210,224); settle();
    assert(!s.v.progress && !s.v.timer);
    go_page(3);
    tap(825,34); assert(s.v.detail==EDIT);
    tap(210,224); assert(s.v.picked==17);
    tap(120,110); tap(865,30);
    assert(s.v.prefs.order[0]==MUSIC && valid_prefs(&s.v.prefs));
    tap(120,110); assert(s.v.detail==MUSIC);
    tap(320,260); assert(!s.music_request);
    s.v.music.state=MUSIC_PLAYING;
    tap(320,260); assert(s.music_request==PAUSE_TRACK);
    s.v.music.state=MUSIC_PAUSED;
    tap(320,260); assert(s.music_request==PLAY_TRACK);
    tap(92,260); assert(s.music_request==PREVIOUS_TRACK);
    tap(520,260); assert(s.music_request==NEXT_TRACK);
    tap(100,32); assert(!s.v.detail && s.page==3);
    tap(120,110); s.v.music.state=MUSIC_EMPTY;
    tap(810,260); assert(s.action==MUSIC_APP && s.mode==CLOSING);
    s=(Shade){0}; ms=0;
}
static void shortcut_checks(void) {
    Shortcut key={0};
    assert(!shortcut_update(&key,10,false));
    assert(shortcut_update(&key,20,true) && key.disabled);
    for(unsigned i=21;i<3000;i+=17) assert(!shortcut_update(&key,i,true));
    assert(!shortcut_update(&key,3002,false));
    assert(!shortcut_update(&key,3019,true) && key.disabled);
    assert(!shortcut_update(&key,3100,false));
    assert(shortcut_update(&key,3140,true) && !key.disabled);
    assert(!shortcut_update(&key,0xfffffff0u,true));
    assert(!shortcut_update(&key,50,false));
    assert(shortcut_update(&key,70,true) && key.disabled);

    Shade panel={0};
    init_shade(&panel);
    panel.mode=PRESS; panel.v.reveal=PANEL; panel.v.detail=POWER_MENU;
    panel.target=panel.v.confirm=panel.v.pressed=REBOOT;
    panel.v.progress=93; panel.power=REBOOT; panel.radio=WIFI; panel.action=SHOT;
    panel.v.timer=TIMER_15; panel.v.fps_on=true;
    panel.v.rear_locked=true; panel.v.seconds=21;
    pause_shade(&panel);
    assert(!captures(&panel) && !panel.v.reveal && !panel.v.detail);
    assert(!panel.power && !panel.action && !panel.radio && !panel.v.timer);
    assert(!panel.target && !panel.v.pressed && !panel.v.progress && !panel.v.confirm);
    assert(!panel.v.rear_locked && !panel.v.seconds && panel.v.fps_on);
    step(&panel,100,1,4,400,2,false); step(&panel,117,1,4,400,200,false);
    assert(!captures(&panel));
    step(&panel,134,0,0,0,0,false);
    step(&panel,151,1,5,400,2,false); step(&panel,168,1,5,400,200,false);
    assert(panel.mode==DRAG && panel.v.reveal==198);
    panel.v.rear_off=true;
    pause_shade(&panel);
    assert(!captures(&panel) && !panel.v.reveal && panel.v.rear_off && panel.v.rear_locked);
    uint32_t row[NOTICE_W];
    for(int y=0;y<NOTICE_H;y++) for(int on=0;on<2;on++) {
        int dx=notice_row(on,y,row);
        assert(dx>=0 && dx<NOTICE_W/2);
        for(int x=dx;x<NOTICE_W-dx;x++) assert((row[x]>>24)==255);
    }
}
static void check(void) {
    shortcut_checks();
    dismissal_checks();
    swipe_and_music_checks();
    hold_checks();
    radio_checks();
    wifi_sync_checks();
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
    /* Same finger resumes after missing polls, both before and after capture. */
    touch(1,475,5); up(); up();
    assert(s.mode==TRACK && !captures(&s));
    touch(1,475,43); up(); up();
    assert(s.mode==DRAG && s.v.reveal==38);
    touch(1,475,180); up(); assert(s.mode==OPENING);
    settle(); assert(s.mode==OPEN && s.v.reveal==PANEL);
    tap(480,475); settle(); assert(s.mode==IDLE);
    /* A real short pull still closes, even across unsigned clock wrap. */
    ms=0xffffffd0u;
    touch(1,475,5); touch(1,475,43); settle();
    assert(s.mode==IDLE && !s.v.reveal);
    touch(1,475,5); touch(1,475,43); up();
    step(&s,ms+=17,1,8,475,165,false);
    settle(); assert(s.mode==IDLE && !s.v.reveal);
    touch(1,475,5); touch(1,475,43); up(); touch(2,475,160);
    settle(); assert(s.mode==IDLE && !s.v.reveal);
    touch(1,450,54); touch(1,500,193); settle(); assert(s.mode==OPEN);
    tap(800,430); settle(); assert(!captures(&s));
    touch(1,400,3); touch(1,400,120); assert(s.v.reveal==117 && captures(&s));
    touch(2,400,123); settle(); assert(!captures(&s));
    touch(1,200,2); touch(1,200,150);
    step(&s,ms+=17,1,3,200,160,false); settle(); assert(!captures(&s));
    pull(SYSTEM_CORNER_X-1,120); assert(s.mode==OPEN && !s.v.confirm && s.v.reveal==PANEL);
    tap(TOGGLE_X,AUDIO_Y); assert(s.v.volume==0 && s.save_volume);
    tap(TOGGLE_X,AUDIO_Y); assert(s.v.volume==18);
    tap(TOGGLE_X,LIGHT_Y); assert(s.v.dim && s.v.light==8);
    tap(TOGGLE_X,LIGHT_Y); assert(!s.v.dim && s.v.light==50);
    touch(1,620,LIGHT_Y); touch(1,958,LIGHT_Y); up();
    assert(s.v.light==100 && s.save_light);
    touch(1,SLIDER_X,LIGHT_Y); up(); assert(s.v.light==1);
    s.v.ceiling=21; tap(SLIDER_END,AUDIO_Y); assert(s.v.volume==21);
    s.v.volume=-1; tap(TOGGLE_X,AUDIO_Y); assert(s.v.volume==-1);
    tap(210,224); assert(s.v.timer);
    s.v.wifi=1; s.v.flight=0;
    tap(120,110); assert(s.radio==WIFI && !s.power);
    s.radio=NONE; s.v.flight=1; tap(120,110); assert(!s.radio);
    s.v.flight=-1;
    ms+=CONFIRM_MS+1; up(); assert(!s.v.confirm);
    tap(120,110); tap(TOGGLE_X,LIGHT_Y); assert(!s.v.confirm && !s.power);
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
    /* In a game the right edge still works, and tapping below closes. */
    step(&s,ms+=17,1,7,959,4,true);
    touch(1,959,190); up(); settle(); assert(s.mode==OPEN && captures(&s));
    tap(810,450); settle(); assert(!captures(&s));
    pull(70,180); ms+=20200; settle(); assert(!captures(&s));
    ms+=900000; up(); assert(!s.v.timer);
    ms=0xffffff80u; pull(150,180); assert(s.mode==OPEN);
    pull(450,155); assert(s.v.reveal==PANEL); tap(913,33); assert(s.v.detail==POWER_MENU);
    tap(250,190); tap(250,190); settle(); assert(s.power && !captures(&s));

    assert(s.power==SLEEP);
    s.power=NONE;
    pull(470,220);
    s.v.timer=TIMER_OFF;
    for(int i=1;i<=TIMER_COUNT;i++) {
        tap(210,224);
        assert(s.v.timer==i%TIMER_COUNT);
    }
    const uint32_t durations[]={5,15,30,60,120};
    for(int i=0;i<5;i++) {
        s.v.timer=i+1; s.started=ms;
        ms+=60000*durations[i]-18; up(); assert(s.v.timer==i+1);
        up(); assert(s.v.timer==0); settle();
    }
    pull(500,240); tap(210,224); assert(s.v.timer==1);
    touch(1,210,224); ms+=660; up(); assert(!s.v.timer);
    touch(1,440,224); touch(1,400,224); settle();
    assert(!s.page && !s.v.confirm && !s.power);
    touch(1,440,224); touch(1,90,224); assert(s.v.offset==350);
    touch(2,90,224); settle(); assert(!s.page && !s.v.offset);
    go_page(1); assert(s.v.offset==PAGE_W && !s.v.confirm && !s.power);
    s.v.volume=15; touch(1,620,AUDIO_Y); touch(1,250,AUDIO_Y); settle();
    assert(s.page==1 && s.v.volume==0);
    go_page(0);
    tap(94,224); tap(350,110); assert(!s.radio);
    s.v.flight=0; s.v.bluetooth=1;
    tap(94,224); assert(s.v.confirm==FLIGHT && !s.radio);
    tap(94,224); assert(s.radio==FLIGHT); s.radio=NONE;
    s.v.flight=1; tap(350,110); assert(!s.radio);
    s.v.flight=0; tap(350,110); assert(s.radio==BLUETOOTH); s.radio=NONE;
    go_page(3);
    tap(442,224); assert(s.v.confirm==OFF);
    tap(326,224); assert(s.v.confirm==REBOOT && !s.power);
    tap(326,224); assert(!s.power && !s.v.confirm);
    tap(326,224); touch(1,326,224); touch(1,480,224); settle();
    assert(s.page==2 && !s.power && !s.v.confirm && s.v.offset==2*PAGE_W);
    for(int power=REBOOT;power<=OFF;power++) {
        tap(913,33); assert(s.v.detail==POWER_MENU);
        int x=power==REBOOT?480:710;
        tap(x,190); ms+=CONFIRM_MS; up(); assert(!s.v.confirm);
        tap(x,190); touch(1,x,190); ms+=HOLD_MS; touch(1,x,190);
        assert(s.v.progress==100 && !s.power);
        touch(2,x,190); settle(); assert(!s.power && !s.v.confirm);
        tap(x,190); touch(1,x,190); ms+=HOLD_MS; touch(1,x,190); settle();
        assert(s.power==power && !captures(&s));
        s.power=NONE;
        pull(430,240); assert(!s.page && s.mode==OPEN);
    }
    go_page(PAGES-1);
    touch(1,440,224); touch(1,90,224); settle(); assert(s.page==PAGES-1);
    tap(810,110); assert(s.v.detail==BATTERY); tap(100,30);
    go_page(1); tap(326,224); assert(s.v.detail==STORAGE); tap(800,260);
    go_page(0);
    tap(442,224); assert(s.v.fps_on);
    tap(442,224); assert(!s.v.fps_on);
    tap(596,110); assert(s.v.detail==PROFILE);
    tap(698,238); assert(s.action==PROFILE && s.v.profile==3);
    s.action=NONE;
    tap(784,66); assert(!s.v.detail && !s.page && !s.action && s.v.profile==3);
    tap(596,110); tap(100,30); assert(!s.v.detail && !s.page);
    go_page(2); tap(442,224); assert(s.v.detail==TOUCHPAD);
    tap(350,260); assert(s.v.rear_locked && s.v.seconds==300);
    tap(100,260); assert(!s.v.rear_locked && !s.v.seconds);
    assert(!s.save_rear);
    tap(570,260); assert(s.v.rear_locked && s.v.rear_off && s.save_rear && !s.v.seconds);
    s.save_rear=false;
    ms+=900000; settle(); assert(s.mode==IDLE && s.v.rear_locked && s.v.rear_off);
    pull(490,190); go_page(2); tap(442,224);
    tap(570,260); assert(s.v.rear_off && !s.save_rear);
    tap(100,260); assert(!s.v.rear_locked && !s.v.rear_off && s.save_rear);
    tap(570,260); s.save_rear=false;
    tap(350,260); assert(!s.v.rear_off && s.save_rear && s.v.seconds==300);
    tap(810,260); assert(!s.v.detail && s.v.rear_locked);
    tap(810,450); settle(); assert(s.v.rear_locked && !captures(&s));
    pull(490,190); assert(s.mode==OPEN && s.v.rear_locked);
    ms+=300000; settle(); assert(!s.v.rear_locked && !captures(&s));
    pull(480,190);
    touch(1,120,110); ms+=610; up();
    assert(s.v.detail==WIFI_LIST && s.wifi_request==-1 && !s.radio);
    s.wifi_request=0;
    tap(800,140); assert(!s.wifi_request);
    WifiList results={.status=NET_READY,.connected=1};
    assert(add_network(&results,"Home",1)==1);
    assert(add_network(&results,"Home",2)==1 && results.count==1);
    assert(!add_network(&results,"",5));
    assert(!add_network(&results,"Bad slot",31));
    assert(add_network(&results,"Loft",5)==5);
    assert(add_network(&results,"01234567890123456789012345678901",22)==22);
    assert(add_network(&results,"Studio",30)==30);
    update_networks(&s,&results);
    assert(s.v.networks.count==4 && s.v.networks.rows[1].slot==5);
    tap(600,140); assert(!s.wifi_request);
    tap(800,330); assert(s.v.networks.start==3 && s.v.networks.rows[0].slot==30);
    tap(800,220); assert(!s.wifi_request);
    tap(110,330); assert(s.v.networks.start==0);
    tap(100,210); assert(s.wifi_request==5 && s.v.networks.status==NET_JOINING);
    s.wifi_request=0; tap(800,256); assert(!s.wifi_request);
    results.connected=5; update_networks(&s,&results);
    tap(800,210); assert(!s.wifi_request);
    tap(820,88); assert(s.wifi_request==-1 && !s.v.networks.count);
    s.wifi_request=0; update_networks(&s,&results);
    tap(640,88); assert(s.v.detail==NETWORK); tap(110,37);
    s.v.flight=1; touch(1,120,110); ms+=610; up();
    assert(s.v.detail==WIFI_LIST && !s.wifi_request && !s.radio);
    tap(800,210); assert(!s.wifi_request); tap(110,37); s.v.flight=0;
    go_page(1);
    touch(1,350,110); ms+=610; up(); assert(s.v.detail==DEVICES); tap(110,37);
    go_page(2);
    s.v.ftp=s.v.ssh=1;
    for(int i=0;i<2;i++) {
        tap(94+116*i,224); assert(s.v.detail==FTP+i);
        s.action=NONE; tap(100,260); assert(!s.action);
        tap(100,260); assert(s.action==FTP+i); tap(100,30);
    }
    Preferences saved=s.v.prefs;
    saved.order[0]=DEVICES; saved.order[9]=WIFI;
    assert(valid_prefs(&saved));
    saved.order[1]=WIFI; assert(!valid_prefs(&saved));
    go_page(3); tap(94,224); assert(s.v.detail==STYLE);
    /* Older layout files stored the transparency setting at byte 3. */
    assert(sizeof(Preferences)==24);
    for(unsigned setting=1;setting<=2;setting++) {
        Preferences old=s.v.prefs;
        ((unsigned char *)&old)[3]=setting;
        assert(valid_prefs(&old) && old.reserved==setting);
        assert(!memcmp(old.order,s.v.prefs.order,TILES));
    }
    tap(115,265); tap(311,265);
    assert(s.v.prefs.accent==1 && s.v.prefs.shape==1);
    s.save_prefs=false;
    tap(521,265);
    assert(s.save_prefs && !s.v.prefs.accent && !s.v.prefs.shape && s.v.detail==STYLE);
    s.save_prefs=false;
    tap(810,265);
    assert(!s.v.detail && !s.save_prefs && s.page==3);
    assert(s.v.reveal==PANEL);
    tap(810,450); settle();
    /* A normal Settings tap can never request a shell restart. */
    s.action=NONE;
    pull(480,190); go_page(1);
    tap(442,224); settle(); assert(s.action==SETTINGS && !captures(&s));
    s.action=NONE;
    pull(480,190); go_page(1);
    touch(1,442,224); ms+=600; up(); assert(s.v.detail==SETTINGS && !s.action);
    tap(110,265); assert(!s.action); ms+=CONFIRM_MS; up(); assert(!s.v.confirm);
    tap(110,265); tap(110,265); settle(); assert(s.action==SHELL && !captures(&s));
    s.action=NONE;
    pull(480,190);
    tap(326,224); settle(); assert(s.action==SHOT && !captures(&s));
    s.action=NONE;
    /* Exercise every scanline with canaries, including unavailable readings. */
    uint32_t buf[WIDTH+2]={0};
    for(int i=0;i<TILES;i++) s.v.draft[i]=s.v.prefs.order[i];
    for(int d=0;d<=WIFI_LIST;d++) {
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
        s.v.offset=limit(i*12,0,PAGE_W);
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
        s.v.offset=(PAGE_W*k)/4;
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
    for(int dx=0;dx<=(PAGES-1)*PAGE_W;dx++) {
        s.v.offset=dx;
        for(int y=TILE_Y;y<TILE_Y+TILE_H;y++) {
            render_row(&s.v,y,buf+1);
            assert(!buf[0] && !buf[WIDTH+1]);
        }
    }
    s.v.reveal=0;
    for(int i=0;i<150000;i++) {
        touch(rand()%5==0?2:rand()%2,rand()%960,rand()%544);
        assert(s.v.offset>=0 && s.v.offset<=(PAGES-1)*PAGE_W);
        assert(s.v.reveal>=0 && s.v.reveal<=PANEL);
        assert(s.v.light>0 && s.v.light<=100);
        assert(s.v.volume>=-1 && s.v.volume<=30);
    }
    puts("PASS: backdrop taps and drags, panel-wide dismissal, slider gestures, diagonal paging, hold rings, Music controls, tile swaps, cancellation, clock resets, audio dropout, reconnect, stale command expiry, 12h clock, clock limits, restore, overrides, FPS stats, pixel cache, CPU Back, four pages and pinned tiles, system corner, game swipes, persistent and timed rear lock, Wi-Fi picker and toggle sync, service confirmation, themes, power confirmation, radio requests, timers, gestures, all tile offsets, 5 resolutions, 150,000 random samples");
}
/* Drive the real gesture recognizer with sample settings for the README. */
static void frame(int duration,int x,int y) {
    uint32_t row[WIDTH];
    printf("%d %d %d %d\n",s.v.reveal,duration,x,y);
    for(int i=PANEL-s.v.reveal;i<PANEL;i++) {
        render_row(&s.v,i,row);
        fwrite(row,sizeof row,1,stdout);
    }
}
static void show(int duration) { frame(duration,-1,-1); }
static void drag(int x,int y,int duration) {
    touch(1,x,y);
    frame(duration,x,y);
}
static void click(int x,int y,int hold) {
    drag(x,y,150); up(); show(hold);
}
static void next_page(int page,int delay) {
    for(int x=450;x>=50;x-=40) drag(x,224,30);
    for(int i=0;i<10 && s.mode!=OPEN;i++) { up(); show(20); }
    settle(); assert(s.page==page);
    show(delay);
}
static void demo(void) {
    init_shade(&s); s.v.light=65; s.v.volume=12; s.v.ceiling=30;
    s.v.wifi=s.v.ftp=s.v.ssh=1; s.v.rx=128; s.v.tx=28; s.v.remaining=253;
    s.v.ip=0x0a0200c0; s.v.battery=44; s.v.minutes=18*60+42;
    s.v.flight=0; s.v.bluetooth=1; s.v.clocks[0]=333; s.v.clocks[1]=166; s.v.clocks[2]=166; s.v.clocks[3]=111;
    s.v.health=94; s.v.cycles=125; s.v.capacity=2070; s.v.voltage=4025; s.v.temp=28;
    show(460);
    drag(490,5,90);
    for(int y=20;y<316;y+=26) drag(490,y,30);
    for(int i=0;i<10;i++) { up(); show(20); }
    show(1400);
    for(int x=740;x>=668;x-=6) drag(x,LIGHT_Y,30);
    up(); show(350);
    drag(120,110,30);
    for(int i=0;i<16;i++) { ms+=16; drag(120,110,30); }
    ms+=16; touch(1,120,110);
    assert(s.v.detail==WIFI_LIST && s.mode==WAIT_UP);
    up(); show(370); s.wifi_request=0;
    WifiList demo_list={.connected=1,.status=NET_READY};
    add_network(&demo_list,"Home",1); add_network(&demo_list,"Studio",2);
    update_networks(&s,&demo_list); show(1320); click(100,30,370);
    click(210,224,580); click(210,224,610);
    click(596,110,1230); assert(s.v.detail==PROFILE);
    click(238,140,720); click(575,261,930);
    assert(s.v.detail==TUNE && s.v.pending_mhz==444 && !s.action);
    click(807,331,400);
    s.v.fps=59; s.v.fps_mean=58; s.v.fps_max=60; s.v.fps_min=54; s.v.samples=38;
    click(680,66,1200); click(815,261,350); click(784,66,370);
    assert(!s.v.detail && !s.action);
    next_page(1,980);
    click(94,224,1200); click(110,34,380);
    next_page(2,980);
    click(442,224,850); assert(s.v.detail==TOUCHPAD);
    click(565,260,950); click(120,260,460); click(810,260,330);
    next_page(3,1020);
    click(825,34,600); click(210,224,690); click(350,110,780);
    click(865,30,920);
    assert(s.save_prefs && !s.v.detail && s.v.prefs.order[1]==MUSIC);
    click(339,110,150); assert(s.v.detail==MUSIC);
    s.v.music=(MusicInfo){.state=MUSIC_PLAYING,.title="Midnight Drive",.artist="Neon Avenue",
                           .position=82,.duration=233};
    show(1050); click(360,262,60); assert(s.music_request==PAUSE_TRACK);
    s.v.music.state=MUSIC_PAUSED;
    show(920); click(110,34,430);
    click(913,33,1040); click(110,34,540);
    drag(490,506,170);
    for(int y=488;y>219;y-=18) drag(490,y,30);
    assert(s.mode==LIFT && s.v.reveal<PANEL-DISMISS_DISTANCE);
    for(int i=0;i<11;i++) { up(); show(20); }
    assert(!s.v.reveal);
}
int main(int argc,char **argv) {
    (void)argv;
    if(argc>1) demo(); else check();
}
