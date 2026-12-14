#pragma once
#include <stdint.h>

enum { MUSIC_LOADING, MUSIC_PLAYING, MUSIC_PAUSED, MUSIC_EMPTY, MUSIC_UNAVAILABLE };
enum { READ_PLAYER=16, PLAY_TRACK, PAUSE_TRACK, NEXT_TRACK, PREVIOUS_TRACK };
typedef struct {
    uint32_t state, position, duration; /* whole seconds */
    char title[64],artist[64];
} MusicInfo;
static inline int has_track(const MusicInfo *m) {
    return m->state==MUSIC_PLAYING || m->state==MUSIC_PAUSED;
}
