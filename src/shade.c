#include "shade.h"
static const unsigned durations[TIMER_COUNT]={0,5,15,30,60,120};
static int mag(int x) { return x<0?-x:x; }
void init_shade(Shade *s) {
    s->v.light=50;
    s->v.flight=s->v.bluetooth=-1;
    s->v.volume=s->v.battery=s->v.minutes=-1;
    s->old_volume=6;
    s->old_light=50;
}
static int hit(int page,int x,int y) {
    if(y>=PANEL) return BACKDROP;
    if(y<76 && x>=846) return CLOSE;
    if(y>=TILE_Y && y<TILE_Y+TILE_H && x>=TILE_X && x<TILE_X+3*TILE_STEP+TILE_W
       && (x-TILE_X)%TILE_STEP<TILE_W) return SOUND+4*page+(x-TILE_X)/TILE_STEP;
    if(x>=SLIDER_X-20 && x<=SLIDER_END+20) {
        if(mag(y-LIGHT_Y)<=29) return LIGHT;
        if(mag(y-AUDIO_Y)<=29) return AUDIO;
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
    if(s->v.volume<0) return;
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
static void tap(Shade *s,uint32_t now) {
    View *v=&s->v;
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
void step(Shade *s,uint32_t ms,int count,int id,int x,int y) {
    View *v=&s->v;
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
            s->page=v->offset=0;
            s->mode=y<=EDGE?TRACK:PASS;
            return;
        }
        s->mode=PRESS;
        s->target=v->pressed=hit(s->page,x,y);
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
            if(mag(v->offset-s->page*WIDTH)>=PAGE_THRESHOLD) s->page=1-s->page;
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
        else if(s->sy>=TILE_Y-6 && s->sy<=TILE_Y+TILE_H+20 && dx>=14 && dx>mag(dy)) {
            commit(s); s->mode=PAN; v->confirm=NONE;
        } else if(dy < -14 && -dy>dx) {
            commit(s); s->mode=LIFT; v->confirm=NONE;
        } else if(dx>24 || mag(dy)>24 || hit(s->page,x,y)!=s->target) {
            commit(s); v->confirm=NONE;
        } else if((s->target==OFF || s->target==REBOOT) && v->confirm==s->target) {
            unsigned held=ms-s->down;
            v->progress=held>=HOLD_MS?100:(int)(100*held/HOLD_MS);
        }
    }
    if(s->mode==PAN) v->offset=limit(s->page*WIDTH+s->sx-x,0,WIDTH);
    if(s->mode==LIFT) v->reveal=limit(PANEL+dy,0,PANEL);
}
