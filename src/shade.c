#include "shade.h"
static const unsigned durations[TIMER_COUNT]={0,5,15,30,60,120};
static int mag(int x) { return x<0?-x:x; }
bool valid_prefs(const Preferences *p) {
    if(p->version!=1 || p->accent>=5 || p->shape>=3 || p->opacity>=3) return false;
    unsigned seen=0;
    for(int i=0;i<TILES;i++) {
        if(p->order[i]<SOUND || p->order[i]>TILES) return false;
        seen|=1u<<p->order[i];
    }
    return seen==(2u<<TILES)-2;
}
void init_shade(Shade *s) {
    s->v.light=50;
    for(int i=0;i<CLOCK_COUNT;i++) s->v.clocks[i]=-1;
    s->v.prefs.version=1;
    for(int i=0;i<TILES;i++) s->v.prefs.order[i]=i+1;
    s->v.wifi=s->v.ftp=s->v.ssh=s->v.remaining=s->v.rx=s->v.tx=-1;
    s->v.health=s->v.cycles=s->v.temp=s->v.voltage=s->v.capacity=-1;
    for(int i=0;i<4;i++) s->v.free_mb[i]=-1;
    s->v.flight=s->v.bluetooth=-1;
    s->v.volume=s->v.battery=s->v.minutes=-1;
    s->old_volume=6;
    s->old_light=50;
}
static int slot(const Shade *s,int x,int y) {
    if(x<TILE_X || x>=TILE_X+4*TILE_STEP || (x-TILE_X)%TILE_STEP>=TILE_W || y<TILE_Y) return -1;
    if(y>=TILE_Y+TILE_H) return -1;
    return 4*s->page+(x-TILE_X)/TILE_STEP;
}
static int hit(const Shade *s,int x,int y) {
    const View *v=&s->v;
    if(y>=PANEL) return BACKDROP;
    if(y<76) {
        if(x>=846) return CLOSE;
        if(v->detail) return x<240?BACK:NONE;
        if(x>=218 && x<305) return STYLE;
        if(x>=310 && x<397) return EDIT;
    }
    if(v->detail==EDIT) {
        if(slot(s,x,y)>=0) return PICK_TILE;
        if(y>=285 && y<350 && x>=TILE_X && x<924 && (x-TILE_X)%TILE_STEP<TILE_W) {
            static const int controls[]={RESET_ORDER,NONE,CANCEL_ORDER,SAVE_ORDER};
            return controls[(x-TILE_X)/TILE_STEP];
        }
        return NONE;
    }
    if(v->detail) {
        if((v->detail==PROFILE || v->detail==TUNE) && x>=TILE_X && x<924 && (x-TILE_X)%TILE_STEP<TILE_W) {
            int k=(x-TILE_X)/TILE_STEP;
            if(y>=119 && y<205) return CLOCK_CPU+k;
            if(y>=PROFILE_BACK_Y && y<PROFILE_BACK_Y+PROFILE_BACK_H) {
                if(k==3) return v->detail==PROFILE?BACK:RETURN_PROFILE;
                if(v->detail==TUNE && k==0) return RESET_CLOCK;
                if(v->detail==PROFILE && k<2) return k==0?TUNE:STATS;
            }
        }
        if(y>=225 && y<302 && x>=36 && x<924 && (x-36)%225<TILE_W) return FIRST+(x-36)/225;
        return NONE;
    }
    int at=slot(s,x,y);
    if(at>=0) return v->prefs.order[at];
    if(x>=SLIDER_X-20 && x<=SLIDER_END+20) {
        if(mag(y-LIGHT_Y)<=29) return LIGHT;
        if(mag(y-AUDIO_Y)<=29 && !v->audio_offline) return AUDIO;
    }
    return NONE;
}
bool captures(const Shade *s) {
    return s->mode!=IDLE && s->mode!=PASS && s->mode!=TRACK;
}
static void commit(Shade *s) {
    if(s->target==LIGHT) s->save_light=true;
    if(s->target==AUDIO) s->save_volume=true;
    s->v.progress=0;
    s->target=s->v.pressed=NONE;
}
void dismiss(Shade *s) {
    commit(s);
    s->mode=CLOSING;
    s->v.confirm=NONE;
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
    case STYLE:
        if(i==0) v->prefs.accent=(v->prefs.accent+1)%5;
        if(i==1) v->prefs.shape=(v->prefs.shape+1)%3;
        if(i==2) v->prefs.opacity=(v->prefs.opacity+1)%3;
        if(i==3) { v->prefs.accent=v->prefs.shape=v->prefs.opacity=0; }
        s->save_prefs=true;
        break;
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
        if(i<2) {
            v->rear_locked=i==1;
            s->rear_start=now;
            v->seconds=v->rear_locked?300:0;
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
        if(i==0 && v->wifi>=0 && v->flight==0) s->radio=WIFI;
        break;
    }
    if(i==3 && v->detail!=PROFILE && v->detail!=STYLE) v->detail=NONE;
}
static void tap(Shade *s,uint32_t now) {
    View *v=&s->v;
    if(now-s->down>=550) {
        switch(s->target) {
        case FPS: v->detail=STATS; v->stats_from_profile=false; return;
        case SETTINGS: v->detail=SETTINGS; return;
        case BLUETOOTH: v->detail=DEVICES; return;
        case WIFI: v->detail=NETWORK; return;
        case DIM: v->detail=STYLE; return;
        case SOUND: return;
        }
    }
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
        v->timer=now-s->down>=650?TIMER_OFF:(v->timer+1)%TIMER_COUNT;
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
    case RESET_ORDER:
        for(int i=0;i<TILES;i++) v->draft[i]=i+1;
        v->picked=-1;
        break;
    case SAVE_ORDER: case CANCEL_ORDER: case BACK:
        if(v->detail==EDIT) {
            if(s->target==SAVE_ORDER) {
                for(int i=0;i<TILES;i++) v->prefs.order[i]=v->draft[i];
                s->save_prefs=true;
            }
            s->page=s->edit_page;
            v->offset=s->page*WIDTH;
        }
        v->detail=NONE;
        break;
    case RESET_CLOCK: s->action=RESET_CLOCK; break;
    case RETURN_PROFILE: v->detail=PROFILE; v->clock_status=CLOCK_IDLE; break;
    case STATS: v->stats_from_profile=true; v->detail=STATS; break;
    case TUNE: tune(v,CPU_CLOCK); break;
    case CLOCK_CPU: case CLOCK_GPU: case CLOCK_BUS: case CLOCK_XBAR:
        tune(v,s->target-CLOCK_CPU); break;
    case FIRST: case SECOND: case THIRD: case FOURTH: choice(s,now); break;
    case NETWORK: case DEVICES: case FTP: case SSH: case TOUCHPAD:
    case STYLE: case STORAGE: case BATTERY:
        v->detail=s->target; break;
    case SHOT: case SETTINGS:
        s->action=s->target; dismiss(s); break;
    case PROFILE: v->detail=PROFILE; v->clock_status=CLOCK_IDLE; break;
    case FPS: toggle_fps(s); break;
    case WIFI:
        if(v->wifi>=0 && v->flight==0) s->radio=WIFI;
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
    if(v->rear_locked) {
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
        int goal=s->page*WIDTH, gap=mag(goal-v->offset);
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
        slide(s,x);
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
    if(!count) {
        switch(s->mode) {
        case TRACK: s->mode=IDLE; break;
        case DRAG: s->mode=v->reveal>=PULL?OPENING:CLOSING; break;
        case LIFT: s->mode=v->reveal<=PANEL-60?CLOSING:OPENING; break;
        case PAN:
            if(mag(v->offset-s->page*WIDTH)>=PAGE_THRESHOLD) s->page+=v->offset>s->page*WIDTH?1:-1;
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
    if(s->mode==PRESS) {
        if(s->target==LIGHT || s->target==AUDIO) slide(s,x);
        else if((!v->detail || v->detail==EDIT) && s->sy>=TILE_Y-6 && s->sy<=TILE_Y+TILE_H+20 && dx>=14 && dx>mag(dy)) {
            commit(s); s->mode=PAN; v->confirm=NONE;
        } else if(dy < -14 && -dy>dx) {
            commit(s); s->mode=LIFT; v->confirm=NONE;
        } else if(dx>24 || mag(dy)>24 || hit(s,x,y)!=s->target) {
            commit(s); v->confirm=NONE;
        } else if((s->target==OFF || s->target==REBOOT) && v->confirm==s->target) {
            unsigned held=ms-s->down;
            v->progress=held>=HOLD_MS?100:(int)(100*held/HOLD_MS);
        }
    }
    if(s->mode==PAN) v->offset=limit(s->page*WIDTH+s->sx-x,0,(PAGES-1)*WIDTH);
    if(s->mode==LIFT) v->reveal=limit(PANEL+dy,0,PANEL);
}
