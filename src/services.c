#include <psp2/appmgr.h>
#include <psp2/kernel/modulemgr.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/kernel/clib.h>
#include <psp2/net/netctl.h>
#include <psp2/registrymgr.h>
#include <psp2/io/fcntl.h>
#include <taihen.h>
#include <stdatomic.h>
#include "bridge.h"

static atomic_int stopping;
static const char *ftp_path="ur0:tai/ftpeverywhere.suprx";

/* Only use the resident VitaSSH service's status and on/off interface. */
typedef struct {
    uint32_t size, op, reserved[3], value, port, extras[3];
    uint8_t payload[1024];
} ServiceRequest;
typedef struct {
    int (*unused[3])(void);
    int (*probe)(int);
    int (*request)(ServiceRequest *);
} Listener;
static Listener listener;
static SceUID ctl=-1;
static int ssh(int cmd,int *port) {
    if(!listener.request) return -1;
    ServiceRequest r;
    sceClibMemset(&r,0,sizeof r);
    r.size=sizeof r;
    r.op=cmd?11:12;
    r.value=cmd==START_SSH?3:4;
    if(listener.request(&r)<0) return -1;
    if(cmd) return 0;
    *port=r.port<=65535?r.port:0;
    return r.value==2?1:r.value==0?0:-1;
}
static int ftp(int cmd) {
    tai_module_info_t module;
    module.size=sizeof module;
    int loaded=taiGetModuleInfo("ftpeverywhere",&module)>=0, result=0;
    if(!loaded) {
        if(cmd==START_FTP) {
            if(sceKernelLoadStartModule(ftp_path,0,NULL,0,NULL,&result)<0 || result<0) return -1;
            return 1;
        }
        int fd=sceIoOpen(ftp_path,SCE_O_RDONLY,0);
        if(fd<0) return -1;
        sceIoClose(fd);
        return 0;
    }
    if(cmd!=STOP_FTP) return 1;
    SceUID uid=sceKernelGetModuleIdByAddr((void *)module.exports_start);
    SceKernelModuleInfo info;
    info.size=sizeof info;
    if(uid<0 || sceKernelGetModuleInfo(uid,&info)<0 ||
       sceClibStrncmp(info.module_name,"ftpeverywhere",sizeof info.module_name)!=0) return -1;
    if(sceKernelStopUnloadModule(uid,0,NULL,0,NULL,&result)<0 || result<0) return -1;
    return 0;
}
#include "radios.h"
static unsigned ip_address(void) {
    int state;
    if(sceNetCtlInetGetState(&state)<0 || state!=SCE_NETCTL_STATE_CONNECTED) return 0;
    SceNetCtlInfo info;
    if(sceNetCtlInetGetInfo(SCE_NETCTL_INFO_GET_IP_ADDRESS,&info)<0) return 0;
    unsigned shift=0,n=0,ip=0;
    for(int i=0;i<16;i++) {
        char c=info.ip_address[i];
        if(c>='0' && c<='9') {
            n=n*10+c-'0';
            if(n>255) return 0;
        } else if(c=='.' && shift<24) {
            ip|=n<<shift; n=0; shift+=8;
        } else return (!c && shift==24)?ip|(n<<24):0;
    }
    return 0;
}
#include "wifi_service.h"
#include "music_service.h"
int servicesThread(unsigned len,void *arg) {
    int f=-1,s=-1,port=0,error=0,refresh=0,attempted=0;
    unsigned ip=0;
    sceKernelDelayThread(4500000);
    while(!atomic_load(&stopping)) {
        int reply=shadeServices(ip,((f+1)<<2)|(s+1),port,error);
        error=0;
        if(reply<0 || reply==0) { refresh=0; sceKernelDelayThread(180000); continue; }
        int cmd=reply&63;
        if(cmd>=READ_PLAYER && cmd<=PREVIOUS_TRACK) {
            music_command((unsigned)reply>>12,cmd);
            cmd=0;
        } else if(reply>>12) { wifi_command((unsigned)reply); refresh=0; }
        if(!attempted) {
            Listener *ptr=&listener;
            int rc=0;
            ctl=sceKernelLoadStartModule("ur0:tai/vitassh_ctl.suprx",sizeof ptr,&ptr,0,NULL,&rc);
            if(ctl<0 || !listener.probe || (listener.probe(0x56530138)&~0x8000)!=0x56530138)
                listener.request=NULL;
            attempted=1;
        }
        if(cmd>=WIFI_ON && cmd<=BT_OFF && set_radio(cmd)<0) error=cmd;
        if(cmd==RELAUNCH && sceAppMgrLaunchAppByName(0,"main",NULL)<0) error=cmd;
        /* A title-ID launch stops at LiveArea. Use the system apps' direct links. */
        if(cmd==OPEN_SETTINGS || cmd==OPEN_MUSIC) {
            const char *uri=cmd==OPEN_MUSIC?"music:":"settings_dlg:";
            if(sceAppMgrLaunchAppByUri(0xFFFFF,uri)<0) error=cmd;
        }
        if((cmd==START_FTP || cmd==STOP_FTP) && ftp(cmd)<0) error=cmd;
        if((cmd==START_SSH || cmd==STOP_SSH) && ssh(cmd,&port)<0) error=cmd;
        if(cmd || --refresh<=0) {
            ip=ip_address();
            f=ftp(0);
            s=ssh(0,&port);
            refresh=10;
        }
        sceKernelDelayThread(85000);
    }
    if(ctl>=0) sceKernelStopUnloadModule(ctl,0,NULL,0,NULL,NULL);
    return 0;
}
void stopServices(void) { atomic_store(&stopping,1); }
