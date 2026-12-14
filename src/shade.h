#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "wifi.h"
#include "music.h"

enum { WIDTH=960, HEIGHT=544, PANEL=368, EDGE=58, PULL=70, DISMISS_DISTANCE=40, SYSTEM_CORNER_X=WIDTH-160,
       TILE_X=36, TILE_STEP=225, TILE_W=213, TILE_Y=168, TILE_H=168, PAGE_W=488, PAGE_X=24, SHORT_STEP=116,
       SLIDER_X=549, SLIDER_END=842, LIGHT_Y=215, AUDIO_Y=289,
       PAGES=4, TILES=20, PAGE_THRESHOLD=68, MENU_HOLD_MS=550, HOLD_MS=900, CONFIRM_MS=4000 };
enum { NONE, SOUND, DIM, AWAKE, WIFI, FLIGHT, BLUETOOTH, REBOOT, OFF,
       NETWORK, DEVICES, FTP, SSH, PROFILE, FPS, SHOT, TOUCHPAD,
       BATTERY, STORAGE, SLEEP, SETTINGS,
       LIGHT, AUDIO, CLOSE, BACKDROP, STYLE, BACK, FIRST, SECOND, THIRD, FOURTH, SHELL,
       TUNE, STATS, CLOCK_CPU, CLOCK_GPU, CLOCK_BUS, CLOCK_XBAR, RETURN_PROFILE,
       RESET_CLOCK, MUSIC, EDIT, MUSIC_APP, PICK_TILE, RESET_ORDER, CANCEL_ORDER, SAVE_ORDER, OLD_ORDER, POWER_MENU, WIFI_LIST, WIFI_REFRESH, WIFI_PREV, WIFI_NEXT, WIFI_INFO, WIFI_ROW };
enum { CPU_CLOCK,GPU_CLOCK,BUS_CLOCK,XBAR_CLOCK,CLOCK_COUNT };
enum { CLOCK_IDLE, CLOCK_OK, CLOCK_REJECTED, CLOCK_CHANGED, CLOCK_RESTORED };
enum { SYSTEM_MODE, SAVER_MODE, BALANCED_MODE, FAST_MODE, CUSTOM_MODE };
enum { IDLE, PASS, TRACK, DRAG, OPENING, OPEN, PRESS, LIFT, CLOSING, WAIT_UP, PAN, SNAP, SLIDING };
enum { TIMER_OFF, TIMER_5, TIMER_15, TIMER_30, TIMER_60, TIMER_120, TIMER_COUNT };

typedef struct {
    /* Keep the fourth byte unused so existing tile orders stay at offset 4. */
    uint8_t version, accent, shape, reserved, order[TILES];
} Preferences;
typedef struct {
    Preferences prefs;
    uint8_t draft[TILES];
    int picked;
    bool has_legacy;
    bool fps_on, wifi_pending;
    int detail, wifi, ftp, ssh, port, remaining, rx, tx;
    uint32_t ip;
    WifiPage networks;
    MusicInfo music;
    int profile, clocks[CLOCK_COUNT], domain, pending_mhz, clock_status;
    bool allow_500, stats_from_profile;
    int fps, fps_min, fps_max, fps_mean, samples;
    bool rear_locked, rear_off;
    int seconds, shot, bt_index, bt_count, bt_state;
    char device[36];
    int health, cycles, temp, voltage, capacity, free_mb[4];
    int reveal, light, volume, ceiling, minutes, battery, pressed;
    int offset, timer, confirm, progress, flight, bluetooth, radio_error;
    bool dim, charging, audio_offline;
} View;
typedef struct {
    View v;
    Preferences previous;
    int mode, sx, sy, finger, target, old_light, old_volume;
    int page, edit_page, power, radio, action;
    unsigned fps_sum;
    bool skip_sample;
    bool save_prefs, save_rear;
    WifiList nearby;
    int wifi_request, music_request;
    uint32_t rear_start;
    uint32_t last, down, armed, started, failed;
    bool dirty_light, dirty_volume, save_light, save_volume;
} Shade;
static inline bool wifi_can_toggle(const View *v) {
    return !v->wifi_pending && v->flight==0 && v->wifi>=0;
}
static inline bool wifi_is_on(const View *v) {
    return wifi_can_toggle(v) && v->wifi==1;
}
static inline const char *wifi_status(const View *v) {
    if(v->flight==1) return "Airplane on";
    if(v->wifi_pending) return "Updating...";
    if(!wifi_can_toggle(v)) return "Unavailable";
    if(!v->wifi) return "Off";
    return v->ip?"Connected":"On";
}
static inline int limit(int x, int a, int b) { return x<a?a:x>b?b:x; }
/* The four pinned buttons and the shortcut strip share these hit boxes. */
static inline int pin_x(int i) {
    static const int pos[]={24,249,481,727};
    return pos[i];
}
static inline int pin_width(int i) {
    static const int width[]={213,220,234,209};
    return width[i];
}
static inline int shortcut_x(int i) { return 94+i*SHORT_STEP; }
enum { PIN_Y=66, PIN_H=88, TOGGLE_X=885 };

enum { PROFILE_BACK_X=711, PROFILE_BACK_W=213, PROFILE_BACK_Y=310, PROFILE_BACK_H=50 };
typedef struct {
    View last;
    bool valid;
} PanelCache;
int refresh_panel(PanelCache *cache,const View *v,uint32_t *canvas);
void init_shade(Shade *s);
typedef struct {
    bool held, disabled;
    uint32_t last_down;
} Shortcut;
bool shortcut_update(Shortcut *key,uint32_t ms,bool pressed);
void pause_shade(Shade *s);
enum { NOTICE_W=190, NOTICE_H=38 };
int notice_row(bool enabled,int y,uint32_t *pixels);
static inline bool in_system_corner(int x,int y) {
    return x>=SYSTEM_CORNER_X && y<=EDGE;
}
void step(Shade *s, uint32_t ms, int count, int id, int x, int y, bool app_in_front);
void dismiss(Shade *s);
void update_networks(Shade *s,const WifiList *results);
bool captures(const Shade *s);
void scaled_row(const View *v, unsigned i, unsigned w, unsigned h, uint32_t *row);
void render_row(const View *v, int y, uint32_t *pixels);
bool valid_prefs(const Preferences *p);
void fps_row(int fps,int y,uint32_t *pixels);
int clock_step(int domain,int current,int direction,bool high);
void sample_fps(Shade *s,int fps);
static inline int clock_hour(int minutes) {
    int hour=minutes/60%12;
    return hour?hour:12;
}
static inline bool clock_pm(int minutes) { return minutes>=720; }
