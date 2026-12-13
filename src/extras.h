#pragma once
#include <psp2kern/io/devctl.h>
#define PREFS "ur0:data/VitaShade.prefs"
static bool preferences(View *v,bool write) {
    if(write && !valid_prefs(&v->prefs)) return false;
    int fd=ksceIoOpen(PREFS,write?SCE_O_CREAT|SCE_O_WRONLY:SCE_O_RDONLY,0666);
    if(fd<0) return false;
    Preferences p;
    bool ok;
    if(write) ok=ksceIoWrite(fd,&v->prefs,sizeof p)==sizeof p;
    else {
        ok=ksceIoRead(fd,&p,sizeof p)==sizeof p && valid_prefs(&p);
        if(ok) v->prefs=p;
    }
    return ksceIoClose(fd)>=0 && ok;
}
static atomic_int network_command,network_state,ssh_port,network_error;
static atomic_uint ip_address;
int shadeServices(unsigned ip,int services,int port,int failed) {
    unsigned saved;
    ENTER_SYSCALL(saved);
    int reply=-1;
    SceUID shell=ksceKernelSysrootGetShellPid();
    if(shell>0 && shell==ksceKernelGetProcessId() && (unsigned)services<=10 &&
       (unsigned)port<=65535 && (unsigned)failed<=BT_OFF) {
        atomic_store(&ip_address,ip);
        atomic_store(&network_state,services);
        atomic_store(&ssh_port,port);
        if(failed) atomic_store(&network_error,failed);
        reply=atomic_exchange(&network_command,0)|(atomic_load(&visible)?POLL:0);
    }
    EXIT_SYSCALL(saved);
    return reply;
}
static SceBtRegisteredInfo paired[16];
static void devices(View *v,bool action) {
    if(v->bluetooth!=1 || v->flight) { v->bt_count=0; return; }
    if(!action) {
        v->bt_count=limit(ksceBtGetRegisteredInfo(0,0,paired,sizeof paired),0,16);
        if(v->bt_index>=v->bt_count) v->bt_index=0;
    }
    if(!v->bt_count || v->bt_index>=v->bt_count) return;
    SceBtRegisteredInfo *d=paired+v->bt_index;
    unsigned char *m=d->mac;
    unsigned a=m[0]|(m[1]<<8)|(m[2]<<16)|((unsigned)m[3]<<24),b=m[4]|(m[5]<<8);
    memcpy(v->device,d->name,sizeof v->device-1);
    v->device[sizeof v->device-1]=0;
    v->bt_state=ksceBtGetConnectingInfo(a,b);
    if(action) {
        int rc=v->bt_state==5?ksceBtStartDisconnect(a,b):ksceBtStartConnect(a,b);
        if(rc<0) v->radio_error=DEVICES;
    }
}
/* These ES4 exports take two clock values. Use only matched pairs so
 * a clock that the picker cannot round-trip stays under external control. */
extern int kscePowerGetGpuClockFrequencyInternal(int *a,int *b);
extern int kscePowerSetGpuClockFrequencyInternal(int a,int b);
static int read_clock(int i) {
    switch(i) {
    case CPU_CLOCK: return kscePowerGetArmClockFrequency();
    case GPU_CLOCK: {
        int a=0,b=0;
        if(kscePowerGetGpuClockFrequencyInternal(&a,&b)<0 || a!=b || a<=0) return -1;
        return a;
    }
    case BUS_CLOCK: return kscePowerGetBusClockFrequency();
    case XBAR_CLOCK: return kscePowerGetGpuXbarClockFrequency();
    }
    return -1;
}
static int write_clock(int i,int mhz) {
    switch(i) {
    case CPU_CLOCK: return kscePowerSetArmClockFrequency(mhz);
    case GPU_CLOCK: return kscePowerSetGpuClockFrequencyInternal(mhz,mhz);
    case BUS_CLOCK: return kscePowerSetBusClockFrequency(mhz);
    case XBAR_CLOCK: return kscePowerSetGpuXbarClockFrequency(mhz);
    }
    return -1;
}
#include "clocks.h"
static void details(View *v) {
    if(v->detail==DEVICES) devices(v,false);
    if(v->detail==STORAGE) {
        static const char *const drives[]={"ux0:","ur0:","uma0:","imc0:"};
        for(int i=0;i<4;i++) {
            SceIoDevInfo info={0};
            v->free_mb[i]=ksceIoDevctl(drives[i],0x3001,NULL,0,&info,sizeof info)<0?-1:(int)(info.free_size>>20);
        }
    }
    if(v->detail==BATTERY) {
        v->health=kscePowerGetBatterySOH();
        v->cycles=kscePowerGetBatteryCycleCount();
        v->capacity=kscePowerGetBatteryFullCapacity();
        int t=kscePowerGetBatteryTemp();
        v->temp=t<0?-1:t/100;
        v->voltage=kscePowerGetBatteryVolt();
    }
    if(v->detail==PROFILE || v->detail==TUNE) read_clocks(v);
}
/* Count only successful socket byte totals. No packet data or endpoints are read. */
static atomic_uint received,sent;
static int count_bytes(int result,atomic_uint *total) {
    if(result>0) atomic_fetch_add_explicit(total,(unsigned)result,memory_order_relaxed);
    return result;
}
static int rx_hook(void *p) { return count_bytes(TAI_CONTINUE(int,ref[RX],p),&received); }
static int tx_hook(void *p) { return count_bytes(TAI_CONTINUE(int,ref[TX],p),&sent); }
static int rxm_hook(int fd,void *p,int f) { return count_bytes(TAI_CONTINUE(int,ref[RXM],fd,p,f),&received); }
static int txm_hook(int fd,void *p,int f) { return count_bytes(TAI_CONTINUE(int,ref[TXM],fd,p,f),&sent); }
static void counters(void) {
    const unsigned ids[]={0x144C9758,0x39796C01,0x32C1AE45,0xAEC6BE5D};
    const void *fn[]={rx_hook,tx_hook,rxm_hook,txm_hook};
    for(int i=0;i<4;i++)
        hooks[RX+i]=taiHookFunctionExportForKernel(KERNEL_PID,&ref[RX+i],"SceNetPs",0x2CBED2C6,ids[i],fn[i]);
}
