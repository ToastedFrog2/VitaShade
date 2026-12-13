#pragma once
/* Request one change at a time. Keep the initial readback only for clocks
 * that are still at our last setting. Never fight a game's clock manager. */
typedef struct {
    int original[CLOCK_COUNT], applied[CLOCK_COUNT];
} ClockSession;
static ClockSession session;
static void read_clocks(View *v) {
    bool lost=false;
    for(int i=0;i<CLOCK_COUNT;i++) {
        int live=read_clock(i);
        v->clocks[i]=live;
        if(live>0 && session.applied[i] && live!=session.applied[i]) {
            session.applied[i]=session.original[i]=0;
            lost=true;
        }
    }
    if(lost) v->clock_status=CLOCK_CHANGED;
    if(session.applied[GPU_CLOCK] || session.applied[BUS_CLOCK] || session.applied[XBAR_CLOCK])
        v->profile=CUSTOM_MODE;
    else switch(session.applied[CPU_CLOCK]) {
        case 0: v->profile=SYSTEM_MODE; break;
        case 222: v->profile=SAVER_MODE; break;
        case 333: v->profile=BALANCED_MODE; break;
        case 444: v->profile=FAST_MODE; break;
        default: v->profile=CUSTOM_MODE; break;
    }
}
static bool change_clock(View *v,int domain,int mhz) {
    if((unsigned)domain>=CLOCK_COUNT || mhz<=0 ||
       clock_step(domain,mhz,0,v->allow_500)!=mhz) return false;
    int old=v->clocks[domain];
    if(old<=0 || (domain==CPU_CLOCK && old>444 && !(old==500 && v->allow_500))) return false;
    if(mhz==old) return true;
    int rc=write_clock(domain,mhz);
    int after=read_clock(domain);
    if(rc<0 || after!=mhz) {
        /* Undo an unexpected change made by this request, including a
         * partially accepted 500 MHz request. Do not retry rejected speeds. */
        if(after!=old) write_clock(domain,old);
        return false;
    }
    if(!session.original[domain]) session.original[domain]=old;
    if(mhz==session.original[domain])
        session.original[domain]=session.applied[domain]=0;
    else session.applied[domain]=mhz;
    return true;
}
static bool restore_clock(int i) {
    if((unsigned)i>=CLOCK_COUNT) return false;
    if(!session.original[i]) return true;
    int current=read_clock(i);
    if(current<=0) return false;
    if(current==session.applied[i] &&
       (write_clock(i,session.original[i])<0 || read_clock(i)!=session.original[i])) return false;
    session.original[i]=session.applied[i]=0;
    return true;
}
static bool restore_clocks(void) {
    bool ok=true;
    for(int i=0;i<CLOCK_COUNT;i++)
        if(!restore_clock(i)) ok=false;
    return ok;
}
static void reset_selected(View *v) {
    int i=v->domain;
    if((unsigned)i>=CLOCK_COUNT) return;
    bool ok=restore_clock(i);
    read_clocks(v);
    v->pending_mhz=clock_step(i,v->clocks[i],0,v->allow_500);
    v->clock_status=ok?CLOCK_RESTORED:CLOCK_REJECTED;
}
static void profile(View *v,bool manual) {
    static const int cpu[]={0,222,333,444};
    int choice=v->profile;
    read_clocks(v);
    bool ok;
    if(manual) ok=change_clock(v,v->domain,v->pending_mhz);
    else if(choice==SYSTEM_MODE) ok=restore_clocks();
    else ok=(unsigned)choice<=FAST_MODE && change_clock(v,CPU_CLOCK,cpu[choice]);
    read_clocks(v);
    v->clock_status=!ok?CLOCK_REJECTED:!manual && !choice?CLOCK_RESTORED:CLOCK_OK;
}
