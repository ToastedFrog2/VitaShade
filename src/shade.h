#pragma once
#include <stdbool.h>
#include <stdint.h>

enum { WIDTH=960, HEIGHT=544, PANEL=368, EDGE=58, PULL=70,
       TILE_X=36, TILE_STEP=225, TILE_W=213, TILE_Y=79, TILE_H=90,
       SLIDER_X=222, SLIDER_END=825, LIGHT_Y=227, AUDIO_Y=292,
       PAGE_THRESHOLD=68, HOLD_MS=900, CONFIRM_MS=4000 };
enum { NONE, SOUND, DIM, AWAKE, SLEEP, FLIGHT, BLUETOOTH, REBOOT, OFF,
       LIGHT, AUDIO, CLOSE, BACKDROP };
enum { IDLE, PASS, TRACK, DRAG, OPENING, OPEN, PRESS, LIFT, CLOSING, WAIT_UP, PAN, SNAP };
enum { TIMER_OFF, TIMER_5, TIMER_15, TIMER_30, TIMER_60, TIMER_120, TIMER_COUNT };

typedef struct {
    int reveal, light, volume, ceiling, minutes, battery, pressed;
    int offset, timer, confirm, progress, flight, bluetooth, radio_error;
    bool dim, charging;
} View;
typedef struct {
    View v;
    int mode, sx, sy, finger, target, old_light, old_volume;
    int page, power, radio;
    uint32_t last, down, armed, started, failed;
    bool dirty_light, dirty_volume, save_light, save_volume;
} Shade;
static inline int limit(int x, int a, int b) { return x<a?a:x>b?b:x; }
void init_shade(Shade *s);
void step(Shade *s, uint32_t ms, int count, int id, int x, int y);
void dismiss(Shade *s);
bool captures(const Shade *s);
void scaled_row(const View *v, unsigned i, unsigned w, unsigned h, uint32_t *row);
void render_row(const View *v, int y, uint32_t *pixels);
