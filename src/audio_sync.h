#pragma once
#include "shade.h"
#include "bridge.h"

/* The helper reports its reading before applying the command it collects.
 * Skip that one echo, then accept the next real reading, including mute. */
enum { PRE_WRITE=1<<24, AUDIO_OFFLINE_MS=6000, COMMAND_US=500000 };
typedef struct {
    unsigned last_valid;
    int level;
    bool valid;
} AudioSync;

static inline void sync_audio(AudioSync *link,Shade *s,unsigned now,
                              int sample,bool pending) {
    View *v=&s->v;
    int level=(sample&LEVEL)-1;
    if(level>=0 && level<=30) {
        link->last_valid=now;
        link->valid=true;
        link->level=level;
        v->ceiling=(sample>>6)&63;
        v->audio_offline=false;
        if(!(sample&PRE_WRITE) && !pending && s->target!=AUDIO)
            v->volume=level;
    }
    if(link->valid && now-link->last_valid>=AUDIO_OFFLINE_MS) {
        link->valid=false;
        v->volume=link->level;
        v->audio_offline=true;
    }
}

/* Keep the command and its expiration in the same atomic word. Low eight
 * bits hold the volume + flags. Unsigned subtraction tolerates timer wrap. */
static inline unsigned audio_command(unsigned us,int volume,bool save) {
    return (us&~255u)|(unsigned)(volume+1)|(save?SAVE:0);
}
static inline int recent_command(unsigned cmd,unsigned us) {
    return us-(cmd&~255u)<COMMAND_US ? (int)(cmd&255u) : 0;
}
