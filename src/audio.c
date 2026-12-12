#include <psp2/kernel/modulemgr.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/rtc.h>
#include <psp2/touch.h>
#include <psp2/avconfig.h>
#include <stdatomic.h>
#include <psp2/io/fcntl.h>
#include <psp2/kernel/clib.h>
#include "bridge.h"

extern int sceAVConfigGetVolCtrlEnable(SceUInt32 *,SceBool *,SceBool *);
extern int sceAVConfigWriteRegSystemVol(int);
static atomic_int running;
static SceUID tid=-1,services=-1;
static void status_line(int tid_value,int result,int volume) {
    char line[104];
    int n=sceClibSnprintf(line,sizeof line,"thread %d, result %d, volume %d\n",tid_value,result,volume);
    int fd=sceIoOpen("ur0:data/VitaShadeAudio.log",SCE_O_WRONLY|SCE_O_CREAT|SCE_O_TRUNC,0666);
    if(fd>=0) {
        if(n>0 && n<(int)sizeof line) sceIoWrite(fd,line,n);
        sceIoClose(fd);
    }
}
static int service(SceSize len,void *arg) {
    /* SceShell loads plugins before it finishes registering its PID. */
    sceKernelDelayThread(3500000);
    int minutes=-1,previous=-2;
    unsigned last_clock=0,last_poll=0;
    int started=0;
    int active=0;
    shadeFront(0,0,0,0);
    while(atomic_load(&running)) {
        SceTouchData data;
        data.reportNum=0;
        if(sceTouchPeek(SCE_TOUCH_PORT_FRONT,&data,1)>0 && data.reportNum) {
            const SceTouchReport *r=data.report;
            shadeFront(data.reportNum,r->id,r->x,r->y);
        }
        /* A delayed wakeup counts towards the poll interval. Don't wait
         * through another batch of sleeps after the shell resumes. */
        unsigned now=(unsigned)sceKernelGetSystemTimeWide();
        if(started && now-last_poll < (active?32000u:200000u)) {
            sceKernelDelayThread(active || data.reportNum ? 8300 : 16667);
            continue;
        }
        last_poll=now;
        SceUInt32 ctrl=0;
        SceBool muted=0, avls=1;
        int n=-1;
        if(!started || now-last_clock>=1000000u) {
            SceDateTime t;
            if(sceRtcGetCurrentClockLocalTime(&t)>=0) minutes=t.hour*60+t.minute;
            last_clock=now;
        }
        if(sceAVConfigGetVolCtrlEnable(&ctrl,&muted,&avls)<0 ||
           sceAVConfigGetSystemVol(&n)<0 || n<0 || n>30) n=-1;
        int cap=avls?21:30;
        int cmd=shadeExchange(minutes,n,cap);
        if(previous!=(cmd<0?-1:0)) {
            status_line(tid,cmd,n);
            previous=cmd<0?-1:0;
        }
        if(cmd<0) {
            sceKernelDelayThread(500000);
            continue;
        }
        int level=(cmd&LEVEL)-1;
        if(level>cap) level=cap;
        if(n>=0 && level>=0 && sceAVConfigSetSystemVol(level)>=0 && (cmd&SAVE))
            sceAVConfigWriteRegSystemVol(level);
        active=cmd&ACTIVE;
        started=1;
        sceKernelDelayThread(active || data.reportNum ? 8300 : 16667);
    }
    return 0;
}
int module_start(SceSize args,const void *argp) {
    atomic_store(&running,1);
    tid=sceKernelCreateThread("VitaShadeAudio",service,0x60,0x4000,0,0,NULL);
    if(tid<0) tid=sceKernelCreateThread("VitaShadeAudio",service,0x10000100,0x4000,0,0,NULL);
    int rc=tid<0?tid:sceKernelStartThread(tid,0,NULL);
    status_line(tid,rc,-1);
    if(tid<0) return SCE_KERNEL_START_FAILED;
    if(rc<0) {
        sceKernelDeleteThread(tid);
        return SCE_KERNEL_START_FAILED;
    }
    services=sceKernelCreateThread("ShadeServices",servicesThread,0x60,0x6000,0,0,NULL);
    if(services<0) services=sceKernelCreateThread("ShadeServices",servicesThread,0x10000100,0x6000,0,0,NULL);
    if(services>=0 && sceKernelStartThread(services,0,NULL)<0) {
        sceKernelDeleteThread(services); services=-1;
    }
    return SCE_KERNEL_START_SUCCESS;
}
int module_stop(SceSize args,const void *argp) {
    atomic_store(&running,0);
    stopServices();
    if(services>=0) {
        if(sceKernelWaitThreadEnd(services,NULL,NULL)<0) return SCE_KERNEL_STOP_FAIL;
        sceKernelDeleteThread(services);
    }
    if(sceKernelWaitThreadEnd(tid,NULL,NULL)<0) return SCE_KERNEL_STOP_FAIL;
    sceKernelDeleteThread(tid);
    return SCE_KERNEL_STOP_SUCCESS;
}
