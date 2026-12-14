/* Host-side model of NetCtl and the registry. No real radio operations. */
#include "bridge.h"
#include <assert.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#define sceClibMemset memset
#define sceClibSnprintf snprintf
typedef struct { char ssid[33]; } SceNetCtlInfo;
enum { SCE_NETCTL_STATE_DISCONNECTED=0, SCE_NETCTL_STATE_CONNECTED=3, SCE_NETCTL_INFO_GET_SSID=7 };
static atomic_int stopping;
static int current=1,disconnects,joins,fail,enabled=1,cancel;
static const char *profiles[31]={[1]="House",[8]="Office",[10]="Far away",[11]="Secure"};
static WifiList last;
static int sceRegMgrGetKeyStr(const char *path,const char *key,char *dest,int len) {
    int n=0;
    assert(sscanf(path,"/CONFIG/NET/%d/WIFI",&n)==1 && n>=1 && n<=30);
    assert(!strcmp(key,"ssid"));
    if(profiles[n]) snprintf(dest,len,"%s",profiles[n]);
    return 0;
}
static int sceRegMgrGetKeyBin(const char *path,const char *key,char *dest,int len) {
    return sceRegMgrGetKeyStr(path,key,dest,len);
}
static int sceRegMgrGetKeyInt(const char *path,const char *key,int *v) {
    (void)path;
    if(!strcmp(key,"wifi_flag")) *v=enabled;
    else if(!strcmp(key,"flight_mode")) *v=0;
    else { assert(!strcmp(key,"wifi_security")); *v=2; }
    return 0;
}
static int sceNetCtlInetGetState(int *s) { *s=current?3:0; return 0; }
static int sceNetCtlInetGetInfo(int type,SceNetCtlInfo *info) {
    assert(type==SCE_NETCTL_INFO_GET_SSID && current);
    strcpy(info->ssid,profiles[current]);
    return 0;
}
static int fake_scan(const void *a,int b,const void *c) { assert(!a&&!b&&!c); return 0; }
static int fake_count(void) { return 5; }
static int fake_entry(int i,void *data) {
    const char *names[]={"Unknown","Office","House","Office","Secure"};
    uint32_t *words=data;
    strcpy((char *)data+24,names[i]);
    words[15]=strlen(names[i]); words[16]=i==4?0:2;
    return 0;
}
static int fake_join(int slot) {
    joins++;
    if(slot==fail) return -1;
    current=slot;
    return 0;
}
static int fake_disconnect(void) { disconnects++; current=0; return 0; }
static int taiGetModuleExportFunc(const char *m,uint32_t lib,uint32_t f,uintptr_t *p) {
    (void)m;(void)lib;(void)f;(void)p;return -1;
}
static void sceKernelDelayThread(int us) { (void)us; }
int shadeWifi(unsigned ticket,const WifiList *result) {
    assert(ticket==1);
    if(cancel) return -1;
    if(result) last=*result;
    return 0;
}
#include "wifi_service.h"
int main(void) {
    wlan=(WifiApi){fake_scan,fake_count,fake_entry,fake_join,fake_disconnect};
    wifi_command(1<<12);
    assert(last.status==NET_READY && last.count==2 && last.connected==1);
    assert(last.rows[1].slot==8 && !strcmp(last.rows[1].name,"Office"));
    assert(!disconnects && !joins);
    wifi_command((1<<12)|(1<<7));
    wifi_command((1<<12)|(10<<7));
    cancel=1; wifi_command((1<<12)|(8<<7)); cancel=0;
    enabled=0; wifi_command((1<<12)|(8<<7)); enabled=1;
    profiles[8]="Replaced"; wifi_command((1<<12)|(8<<7)); profiles[8]="Office";
    assert(!disconnects && !joins);
    fail=8; wifi_command((1<<12)|(8<<7));
    assert(joins==2 && disconnects==1 && current==1 && last.status==NET_FAILED);
    fail=0; wifi_command((1<<12)|(8<<7));
    assert(last.connected==8 && last.status==NET_READY && joins==3 && disconnects==2);
    current=0; wifi_command(1<<12);
    assert(!last.connected && last.count==2);
    wifi_command((1<<12)|(1<<7));
    assert(last.connected==1 && disconnects==2);
    puts("PASS: saved networks, deduplication, stale profiles, cancellation, switch and recovery");
}
