#include "shade.h"
static const unsigned durations[TIMER_COUNT]={0,5,15,30,60,120};
static int mag(int x) { return x<0?-x:x; }
/* Reuse the saved Edit layout slot without rearranging existing layouts. */
_Static_assert(MUSIC==40,"Layout format changed");
static void default_order(uint8_t *order) {
    static const uint8_t layout[TILES]={
        WIFI, BLUETOOTH, PROFILE, BATTERY,
        FLIGHT, AWAKE, SHOT, FPS,
        NETWORK, DEVICES, STORAGE, SETTINGS,
        FTP, SSH, SLEEP, TOUCHPAD,
        STYLE, MUSIC, REBOOT, OFF
    };
    for(int i=0;i<TILES;i++) order[i]=layout[i];
}
bool valid_prefs(const Preferences *p) {
    if((p->version!=1 && p->version!=2) || p->accent>=5 || p->shape>=3) return false;
    unsigned seen=0;
    for(int i=0;i<TILES;i++) {
        int id=p->order[i];
        /* Legacy layouts use Sound/Dim in the two slots now used by Style/Music.
         * Keep the original actions when the user imports the legacy layout. */
        if(p->version==2 && id==STYLE) id=SOUND;
        if(p->version==2 && id==MUSIC) id=DIM;
        if(id<SOUND || id>TILES || (seen&(1u<<id))) return false;
        seen|=1u<<id;
    }
    return true;
}
void init_shade(Shade *s) {
    s->v.light=50;
    for(int i=0;i<CLOCK_COUNT;i++) s->v.clocks[i]=-1;
    s->v.prefs.version=2;
    default_order(s->v.prefs.order);
    s->v.wifi=s->v.ftp=s->v.ssh=s->v.remaining=s->v.rx=s->v.tx=-1;
    s->v.health=s->v.cycles=s->v.temp=s->v.voltage=s->v.capacity=-1;
    for(int i=0;i<4;i++) s->v.free_mb[i]=-1;
    s->v.flight=s->v.bluetooth=-1;
    s->v.volume=s->v.battery=s->v.minutes=-1;
    s->old_volume=6;
    s->old_light=50;
}
static int slot(const Shade *s,int x,int y) {
    if(y>=PIN_Y && y<PIN_Y+PIN_H) {
        for(int i=0;i<4;i++) if(x>=pin_x(i) && x<pin_x(i)+pin_width(i)) return i;
    }
    if(y>=TILE_Y+4 && y<302) {
        for(int i=0;i<4;i++) if(mag(x-shortcut_x(i))<=54) return 4+4*s->page+i;
    }
    return -1;
}
static void wifi_page(Shade *s,int start) {
    WifiPage *p=&s->v.networks;
    p->start=start;
    for(int i=0;i<WIFI_ROWS;i++) {
        if(start+i<p->count) p->rows[i]=s->nearby.rows[start+i];
        else p->rows[i]=(WifiRow){0};
    }
}
void update_networks(Shade *s,const WifiList *results) {
    WifiPage *p=&s->v.networks;
    if(s->v.detail!=WIFI_LIST || !s->v.reveal) return;
    s->nearby=*results;
    p->count=limit(results->count,0,WIFI_RESULTS);
    p->connected=results->connected;
    p->joining=0;
    p->status=results->status;
    for(int i=0;i<p->count;i++) s->nearby.rows[i].name[32]=0;
    wifi_page(s,p->start<p->count?p->start:0);
}
static void show_networks(Shade *s) {
    View *v=&s->v;
    v->detail=WIFI_LIST;
    v->networks=(WifiPage){0};
    if(wifi_is_on(v)) {
        v->networks.status=NET_SEARCH;
        s->wifi_request=-1;
    }
}
static int network_hit(const View *v,int x,int y) {
    const WifiPage *p=&v->networks;
    int busy=p->status==NET_SEARCH || p->status==NET_JOINING;
    if(y>=69 && y<115) {
        if(x>=753 && x<924 && !busy && wifi_is_on(v)) return WIFI_REFRESH;
        if(x>=564 && x<741 && !busy) return WIFI_INFO;
    }
    if(y>=307 && y<360 && !busy) {
        if(x>=36 && x<219 && p->start>0) return WIFI_PREV;
        if(x>=741 && x<924 && p->start+WIFI_ROWS<p->count) return WIFI_NEXT;
    }
    if(busy || !wifi_is_on(v) || x<36 || x>=924 || y<121 || y>=301) return NONE;
    int i=(y-121)/60;
    if((y-121)%60>=54 || !p->rows[i].slot || p->rows[i].slot==p->connected) return NONE;
    return WIFI_ROW+i;
}
static int hit(const Shade *s,int x,int y) {
    const View *v=&s->v;
    if(y>=PANEL) return BACKDROP;
    if(v->detail==PROFILE) {
        if(x<130 || x>=830 || y<31 || y>=337) return BACK;
        if(y>=41 && y<92) {
            if(x>=753) return BACK;
            if(x>=618 && x<741) return STATS;
        }
        if(x>=158 && x<802 && y>=103 && y<187) return CLOCK_CPU+(x-158)/161;
        if(x>=158 && x<802 && y>=204 && y<272 && (x-158)%218<208) return SECOND+(x-158)/218;
        if(y>=281 && y<330 && x>=350 && x<610) return FIRST;
        return NONE;
    }
    if(y<PIN_Y) {
        if(v->detail) {
            if(x<225) return BACK;
            if(v->detail==EDIT) return x>=805?SAVE_ORDER:NONE;
            return x>=864?CLOSE:NONE;
        }
        if(x>=777 && x<=879) return EDIT;
        if(x>=886 && x<948) return POWER_MENU;
        return NONE;
    }
    if(v->detail==EDIT) {
        if(slot(s,x,y)>=0) return PICK_TILE;
        if(y>=260 && y<320) {
            int reset_x=v->has_legacy?631:730;
            if(mag(x-reset_x)<=89) return RESET_ORDER;
            if(x>=732 && x<919 && v->has_legacy) return OLD_ORDER;
        }
        return NONE;
    }
    if(v->detail==WIFI_LIST) return network_hit(v,x,y);
    if(v->detail==POWER_MENU) {
        if(y>=128 && y<257 && x>=144 && x<816 && (x-144)%228<216) {
            static const int actions[]={SLEEP,REBOOT,OFF};
            return actions[(x-144)/228];
        }
        return NONE;
    }
    if(v->detail) {
        if(v->detail==MUSIC && !has_track(&v->music) && x<711) return NONE;
        if(v->detail==NETWORK && y>=225 && y<302 && x>=36 && x<474) {
            if(v->wifi_pending || (x<249 && !wifi_can_toggle(v))) return NONE;
        }
        if(v->detail==TUNE && x>=TILE_X && x<924 && (x-TILE_X)%TILE_STEP<TILE_W) {
            int k=(x-TILE_X)/TILE_STEP;
            if(y>=119 && y<205) return CLOCK_CPU+k;
            if(y>=PROFILE_BACK_Y && y<PROFILE_BACK_Y+PROFILE_BACK_H) {
                if(k==3) return RETURN_PROFILE;
                if(k==0) return RESET_CLOCK;
            }
        }
        if(y>=225 && y<302 && x>=36 && x<924 && (x-36)%225<TILE_W) return FIRST+(x-36)/225;
        return NONE;
    }
    int at=slot(s,x,y);
    if(at>=0) {
        int id=v->prefs.order[at];
        return id==WIFI && v->wifi_pending?NONE:id;
    }
    if(mag(x-TOGGLE_X)<=32) {
        if(mag(y-LIGHT_Y)<=32) return DIM;
        if(mag(y-AUDIO_Y)<=32 && !v->audio_offline) return SOUND;
    }
    if(x>=SLIDER_X-5 && x<=SLIDER_END+5) {
        if(mag(y-LIGHT_Y)<=29) return LIGHT;
        if(mag(y-AUDIO_Y)<=29 && !v->audio_offline) return AUDIO;
    }
    return NONE;
}
bool captures(const Shade *s) {
    return s->mode!=IDLE && s->mode!=PASS && s->mode!=TRACK;
}
static void commit(Shade *s) {
    if(s->mode==SLIDING) {
        if(s->target==LIGHT) s->save_light=true;
        if(s->target==AUDIO) s->save_volume=true;
    }
    s->v.progress=0;
    s->target=s->v.pressed=NONE;
}
void dismiss(Shade *s) {
    commit(s);
    s->mode=CLOSING;
    s->v.confirm=NONE;
}
/* Only feed valid controller samples. A single dropped button report
 * must not turn one long press into a second toggle. */
bool shortcut_update(Shortcut *key,uint32_t ms,bool pressed) {
    if(!pressed) {
        if(ms-key->last_down>=50u) key->held=false;
        return false;
    }
    key->last_down=ms;
    if(key->held) return false;
    key->held=true;
    key->disabled=!key->disabled;
    return true;
}
void pause_shade(Shade *s) {
    /* Cancel even a confirmed power action waiting for the closing animation.
     * PASS waits for fingers already on the glass to lift when resuming. */
    dismiss(s);
    s->mode=PASS;
    s->action=s->power=s->radio=NONE;
    s->v.detail=s->v.reveal=s->page=s->v.offset=0;
    s->v.timer=TIMER_OFF;
    s->v.rear_locked=s->v.rear_off;
    s->v.seconds=0;
    s->skip_sample=true;
}
static void volume(Shade *s, int n) {
    if(s->v.volume<0 || s->v.audio_offline) return;
    if(n==0 && s->v.volume>0) s->old_volume=s->v.volume;
    s->v.volume=limit(n,0,s->v.ceiling);
    s->dirty_volume=true;
}
static void slide(Shade *s,int x) {
    const int w=SLIDER_END-SLIDER_X, dx=limit(x-SLIDER_X,0,w);
    if(s->target==LIGHT) {
        s->v.dim=false;
        s->v.light=1+(99*dx+w/2)/w;
        s->dirty_light=true;
    }
    if(s->target==AUDIO) volume(s,(30*dx+w/2)/w);
}
int clock_step(int domain,int current,int direction,bool high) {
    static const int options[CLOCK_COUNT][7]={
        {111,166,222,333,444,500,0},{55,83,111,166,222,0,0},
        {55,83,111,166,222,0,0},{83,111,166,0,0,0,0}
    };
    if((unsigned)domain>=CLOCK_COUNT || current<=0) return -1;
    const int *steps=options[domain];
    int previous=steps[0];
    for(int i=0;steps[i] && (steps[i]!=500 || high);i++) {
        if(direction<0 && steps[i]>=current) return previous;
        if(direction>0 && steps[i]>current) return steps[i];
        if(!direction && steps[i]>=current) return steps[i];
        previous=steps[i];
    }
    return previous;
}
static void tune(View *v,int domain) {
    v->detail=TUNE;
    v->domain=domain;
    v->clock_status=CLOCK_IDLE;
    v->pending_mhz=clock_step(domain,v->clocks[domain],0,v->allow_500);
}
static void reset_stats(Shade *s) {
    s->v.samples=s->v.fps_mean=s->v.fps_min=s->v.fps_max=0;
    s->fps_sum=0; s->skip_sample=true;
}
static void toggle_fps(Shade *s) {
    s->v.fps_on=!s->v.fps_on;
    if(s->v.fps_on) reset_stats(s);
}
void sample_fps(Shade *s,int fps) {
    View *v=&s->v;
    if(!v->fps_on || v->reveal || s->skip_sample || fps<=0) {
        s->skip_sample=v->reveal!=0;
        return;
    }
    v->fps=limit(fps,1,120);
    if(v->samples>=86400) reset_stats(s);
    if(!v->samples || v->fps<v->fps_min) v->fps_min=v->fps;
    if(v->fps>v->fps_max) v->fps_max=v->fps;
    s->fps_sum+=v->fps;
    v->samples++;
    v->fps_mean=(s->fps_sum+v->samples/2)/v->samples;
}
static void choice(Shade *s,uint32_t now) {
    View *v=&s->v;
    int i=s->target-FIRST;
    switch(v->detail) {
    case MUSIC:
        if(i==3) { s->action=MUSIC_APP; dismiss(s); }
        else if(has_track(&v->music)) {
            s->music_request=i==0?PREVIOUS_TRACK:i==2?NEXT_TRACK:
                v->music.state==MUSIC_PLAYING?PAUSE_TRACK:PLAY_TRACK;
        }
        return;
    case STYLE:
        if(i==0) v->prefs.accent=(v->prefs.accent+1)%5;
        if(i==1) v->prefs.shape=(v->prefs.shape+1)%3;
        if(i==2) v->prefs.accent=v->prefs.shape=0;
        if(i==3) { v->detail=NONE; return; }
        s->save_prefs=true;
        return;
    case PROFILE:
        v->profile=i; s->action=PROFILE; break;
    case TUNE:
        if(i==0 || i==2) {
            v->pending_mhz=clock_step(v->domain,v->pending_mhz,i==0?-1:1,v->allow_500);
            v->clock_status=CLOCK_IDLE;
        } else if(i==3 && v->pending_mhz>0 && v->clocks[v->domain]>0) {
            if(v->pending_mhz==500 && v->confirm!=FOURTH) {
                v->confirm=FOURTH; s->armed=now;
            } else {
                v->confirm=NONE;
                s->action=TUNE;
            }
        }
        return;
    case STATS:
        if(i==0) toggle_fps(s);
        if(i==1) reset_stats(s);
        if(i==3) v->detail=v->stats_from_profile?PROFILE:NONE;
        return;
    case TOUCHPAD:
        if(i<3) {
            if(v->rear_off!=(i==2)) s->save_rear=true;
            v->rear_off=i==2;
            v->rear_locked=i!=0;
            s->rear_start=now;
            v->seconds=i==1?300:0;
        }
        break;
    case DEVICES:
        if(v->bt_count>0 && i<2)
            v->bt_index=(v->bt_index+v->bt_count+(i?1:-1))%v->bt_count;
        else if(i==2 && v->bt_count>0 && v->bluetooth==1 && !v->flight) s->action=DEVICES;
        break;
    case SETTINGS:
        if(i==0) {
            if(v->confirm==FIRST) { s->action=SHELL; dismiss(s); }
            else { v->confirm=FIRST; s->armed=now; }
        }
        break;
    case FTP: case SSH:
        if(i==0 && (v->detail==FTP?v->ftp:v->ssh)>=0) {
            if(v->confirm==FIRST) { s->action=v->detail; v->confirm=NONE; }
            else { v->confirm=FIRST; s->armed=now; }
        }
        break;
    case NETWORK:
        if(i==1 && !v->wifi_pending) show_networks(s);
        if(i==0 && wifi_can_toggle(v)) s->radio=WIFI;
        break;
    }
    if(i==3 && v->detail!=PROFILE) v->detail=NONE;
}
static unsigned hold_duration(const Shade *s) {
    switch(s->target) {
    case WIFI: case BLUETOOTH: case SETTINGS: case FPS: case DIM: return MENU_HOLD_MS;
    case AWAKE: return 650;
    case OFF: case REBOOT: return s->v.confirm==s->target?HOLD_MS:0;
    default: return 0;
    }
}
static bool hold_action(Shade *s,uint32_t now) {
    View *v=&s->v;
    unsigned duration=hold_duration(s);
    if(!duration || now-s->down<duration) return false;
    switch(s->target) {
    case FPS: v->detail=STATS; v->stats_from_profile=false; break;
    case SETTINGS: v->detail=SETTINGS; break;
    case BLUETOOTH: v->detail=DEVICES; break;
    case WIFI: if(!v->wifi_pending) show_networks(s); break;
    case DIM: v->detail=STYLE; break;
    case AWAKE:
        v->timer=TIMER_OFF;
        break;
    default: return false;
    }
    return true;
}
static void tap(Shade *s,uint32_t now) {
    View *v=&s->v;
    /* A release may be the first sample past the threshold. */
    if(hold_action(s,now) || (s->target==SOUND && now-s->down>=MENU_HOLD_MS)) return;
    switch(s->target) {
    case SOUND:
        volume(s,v->volume?0:s->old_volume);
        s->save_volume=true;
        break;
    case DIM:
        if(v->dim) v->light=s->old_light;
        else {
            s->old_light=v->light;
            if(v->light>8) v->light=8;
        }
        v->dim=!v->dim;
        s->dirty_light=s->save_light=true;
        break;
    case AWAKE:
        v->timer=(v->timer+1)%TIMER_COUNT;
        s->started=now;
        break;
    case EDIT:
        s->edit_page=s->page;
        v->picked=-1;
        for(int i=0;i<TILES;i++) v->draft[i]=v->prefs.order[i];
        v->detail=EDIT;
        break;
    case PICK_TILE: {
        int at=slot(s,s->sx,s->sy);
        if(at<0) break;
        if(v->picked<0) v->picked=at;
        else {
            uint8_t id=v->draft[at];
            v->draft[at]=v->draft[v->picked];
            v->draft[v->picked]=id;
            v->picked=-1;
        }
        break;
    }
    case OLD_ORDER:
        if(v->has_legacy) for(int i=0;i<TILES;i++) v->draft[i]=s->previous.order[i];
        v->picked=-1;
        break;
    case RESET_ORDER:
        default_order(v->draft);
        v->picked=-1;
        break;
    case SAVE_ORDER: case CANCEL_ORDER: case BACK:
        if(v->detail==EDIT) {
            if(s->target==SAVE_ORDER) {
                for(int i=0;i<TILES;i++) v->prefs.order[i]=v->draft[i];
                s->save_prefs=true;
            }
            s->page=s->edit_page;
            v->offset=s->page*PAGE_W;
        }
        v->detail=NONE;
        break;
    case WIFI_REFRESH: show_networks(s); break;
    case WIFI_INFO: v->detail=NETWORK; break;
    case WIFI_PREV: wifi_page(s,v->networks.start-WIFI_ROWS); break;
    case WIFI_NEXT: wifi_page(s,v->networks.start+WIFI_ROWS); break;
    case WIFI_ROW: case WIFI_ROW+1: case WIFI_ROW+2: {
        int slot=v->networks.rows[s->target-WIFI_ROW].slot;
        if(slot && slot<=WIFI_SLOTS && slot!=v->networks.connected &&
           wifi_is_on(v) && !s->wifi_request) {
            v->networks.status=NET_JOINING;
            v->networks.joining=slot;
            s->wifi_request=slot;
        }
        break;
    }
    case RESET_CLOCK: s->action=RESET_CLOCK; break;
    case RETURN_PROFILE: v->detail=PROFILE; v->clock_status=CLOCK_IDLE; break;
    case STATS: v->stats_from_profile=true; v->detail=STATS; break;
    case TUNE: tune(v,CPU_CLOCK); break;
    case CLOCK_CPU: case CLOCK_GPU: case CLOCK_BUS: case CLOCK_XBAR:
        tune(v,s->target-CLOCK_CPU); break;
    case FIRST: case SECOND: case THIRD: case FOURTH: choice(s,now); break;
    case NETWORK: case DEVICES: case FTP: case SSH: case TOUCHPAD:
    case MUSIC: case POWER_MENU: case STYLE: case STORAGE: case BATTERY:
        v->detail=s->target; break;
    case SHOT: case SETTINGS:
        s->action=s->target; dismiss(s); break;
    case PROFILE: v->detail=PROFILE; v->clock_status=CLOCK_IDLE; break;
    case FPS: toggle_fps(s); break;
    case WIFI:
        if(wifi_can_toggle(v)) s->radio=WIFI;
        break;
    case BLUETOOTH:
        if(v->bluetooth>=0 && v->flight==0) s->radio=BLUETOOTH;
        break;
    case SLEEP: case FLIGHT: case REBOOT: case OFF:
        if(s->target==FLIGHT && v->flight<0) break;
        if(v->confirm!=s->target) {
            v->confirm=s->target;
            s->armed=now;
        } else if(s->target==FLIGHT) {
            v->confirm=NONE;
            s->radio=FLIGHT;
        } else if(s->target==SLEEP || v->progress==100) {
            s->power=s->target;
            dismiss(s);
        } else v->confirm=NONE;
        break;
    case CLOSE: case BACKDROP: dismiss(s); break;
    }
}
void step(Shade *s,uint32_t ms,int count,int id,int x,int y,bool app_in_front) {
    View *v=&s->v;
    if(v->rear_locked && !v->rear_off) {
        uint32_t elapsed=ms-s->rear_start;
        if(elapsed>=300000) { v->rear_locked=false; v->seconds=0; }
        else v->seconds=300-(int)(elapsed/1000);
    }
    if(v->confirm && ms-s->armed>=CONFIRM_MS && !v->progress) {
        if(s->mode==PRESS && s->target==v->confirm) commit(s);
        v->confirm=NONE;
    }
    if(v->radio_error && ms-s->failed>=2500) v->radio_error=NONE;
    if(v->timer && ms-s->started>=durations[v->timer]*60000u) v->timer=TIMER_OFF;
    if(count) s->last=ms;
    if(s->mode==OPEN && ms-s->last>=20000) dismiss(s);
    if(s->mode==SNAP) {
        int goal=s->page*PAGE_W, gap=mag(goal-v->offset);
        int delta=limit(gap/3+14,0,gap);
        v->offset+=goal>v->offset?delta:-delta;
        if(delta==gap) s->mode=count?WAIT_UP:OPEN;
        return;
    }
    if(s->mode==OPENING || s->mode==CLOSING) {
        bool opening=s->mode==OPENING;
        int gap=opening?PANEL-v->reveal:v->reveal;
        int delta=limit(gap/3+8,0,gap);
        v->reveal+=opening?delta:-delta;
        if(delta==gap) s->mode=count?WAIT_UP:opening?OPEN:IDLE;
        return;
    }
    if(s->mode==WAIT_UP || s->mode==PASS) {
        if(!count) s->mode=v->reveal?OPEN:IDLE;
        return;
    }
    if(s->mode==IDLE || s->mode==OPEN) {
        if(!count) return;
        if(count!=1) { s->mode=v->reveal?WAIT_UP:PASS; return; }
        s->sx=x; s->sy=y; s->down=ms; s->finger=id;
        if(!v->reveal) {
            s->page=v->offset=v->detail=0;
            /* PASS leaves the entire contact with the system, including
             * diagonal unlock gestures that cross out of the corner. */
            bool reserved=!app_in_front && in_system_corner(x,y);
            s->mode=y<=EDGE && !reserved?TRACK:PASS;
            return;
        }
        s->mode=PRESS;
        s->target=v->pressed=hit(s,x,y);
        if(s->target!=v->confirm) v->confirm=NONE;
        return;
    }
    if(count && (count!=1 || id!=s->finger)) {
        v->confirm=NONE;
        if(s->mode==PAN) s->mode=SNAP;
        else if(s->mode==TRACK) s->mode=PASS;
        else if(s->mode==DRAG) dismiss(s);
        else { commit(s); s->mode=v->reveal==PANEL?WAIT_UP:OPENING; }
        return;
    }
    bool slider=s->target==LIGHT || s->target==AUDIO;
    if(!count) {
        /* Foreground touch reports can skip a few polls once capture begins.
         * Keep the initial pull pending without fabricating a contact or
         * delaying release of a completed pull, slider, or tile. */
        if((s->mode==TRACK || s->mode==DRAG) && v->reveal<PULL && ms-s->last<60u)
            return;
        /* Apply a slider tap on release so swiping up over it changes nothing. */
        if(s->mode==PRESS && slider) {
            s->mode=SLIDING;
            slide(s,s->sx);
        }
        switch(s->mode) {
        case SLIDING: commit(s); s->mode=OPEN; break;
        case TRACK: s->mode=IDLE; break;
        case DRAG: s->mode=v->reveal>=PULL?OPENING:CLOSING; break;
        case LIFT: s->mode=v->reveal<=PANEL-DISMISS_DISTANCE?CLOSING:OPENING; break;
        case PAN:
            if(mag(v->offset-s->page*PAGE_W)>=PAGE_THRESHOLD) s->page+=v->offset>s->page*PAGE_W?1:-1;
            s->mode=SNAP;
            break;
        case PRESS: s->mode=OPEN; tap(s,ms); commit(s); break;
        }
        return;
    }
    int dy=y-s->sy, dx=mag(x-s->sx);
    if(s->mode==TRACK) {
        if(ms-s->down>600 || (dx>45 && dx>=dy)) s->mode=PASS;
        else if(dy>=14 && dy>dx) s->mode=DRAG;
    }
    if(s->mode==DRAG) v->reveal=limit(dy,0,PANEL);
    if(s->mode==SLIDING) { slide(s,x); return; }
    if(s->mode==PRESS || s->mode==LIFT) {
        bool strip=(!v->detail || v->detail==EDIT) && s->sx>=PAGE_X && s->sx<PAGE_X+PAGE_W &&
                   s->sy>=TILE_Y && s->sy<TILE_Y+TILE_H;
        /* A page swipe can start with a short upward wobble. Let sideways
         * movement take over a lift, then keep the rest of the drag on that page axis. */
        if(strip && dx>=14 && 3*dx>=2*mag(dy)) {
            commit(s); s->mode=PAN; v->confirm=NONE;
            v->reveal=PANEL;
        }
    }
    if(s->mode==PRESS) {
        /* A pull from the backdrop moves the shade by the finger's travel,
         * even before the contact reaches the bottom of the panel. */
        if(dy < -14 && -dy>dx) {
            commit(s); s->mode=LIFT; v->confirm=NONE;
        } else if(slider && dx>=10 && dx>=mag(dy)) {
            s->mode=SLIDING;
            slide(s,x);
        } else if(dx>24 || mag(dy)>24 || hit(s,x,y)!=s->target) {
            commit(s); v->confirm=NONE;
        } else if(hold_action(s,ms)) {
            /* Consume this contact until lift, including any drift over the new menu. */
            commit(s);
            s->mode=WAIT_UP;
        } else {
            unsigned held=ms-s->down,duration=hold_duration(s);
            if(duration) v->progress=held>=duration?100:(int)(100*held/duration);
        }
    }
    if(s->mode==PAN) v->offset=limit(s->page*PAGE_W+limit(s->sx-x,-PAGE_W,PAGE_W),0,(PAGES-1)*PAGE_W);
    if(s->mode==LIFT) v->reveal=limit(PANEL+dy,0,PANEL);
}
