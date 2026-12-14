#pragma once
/* Optional system NetCtl exports. Resolve them only when the picker is used.
 * The Vita owns authentication and retrieves its own saved profile by number. */
typedef struct {
    int (*scan)(const void *,int,const void *);
    int (*count)(void);
    int (*entry)(int,void *);
    int (*connect_profile)(int);
    int (*disconnect)(void);
} WifiApi;
static WifiApi wlan;
static uintptr_t netctl_fn(uint32_t nid) {
    uintptr_t fn=0;
    if(taiGetModuleExportFunc("SceLibNetCtl",0xc6083ae1,nid,&fn)<0) return 0;
    return fn;
}
static void wifi_api(void) {
    if(!wlan.scan) wlan.scan=(void *)netctl_fn(0x6a56fc3a);
    if(!wlan.count) wlan.count=(void *)netctl_fn(0x47980b9b);
    if(!wlan.entry) wlan.entry=(void *)netctl_fn(0x92eb6b1a);
    if(!wlan.connect_profile) wlan.connect_profile=(void *)netctl_fn(0x67de0c31);
    if(!wlan.disconnect) wlan.disconnect=(void *)netctl_fn(0xdd96da85);
}
typedef struct { char name[33]; int security; } SavedWifi;
static int saved_wifi(int slot,SavedWifi *p) {
    char section[32];
    if(slot<1 || slot>WIFI_SLOTS) return 0;
    sceClibSnprintf(section,sizeof section,"/CONFIG/NET/%02d/WIFI",slot);
    sceClibMemset(p,0,sizeof *p);
    if(sceRegMgrGetKeyStr(section,"ssid",p->name,33)<0 &&
       sceRegMgrGetKeyBin(section,"ssid",p->name,32)<0) return 0;
    p->name[32]=0;
    return p->name[0] && sceRegMgrGetKeyInt(section,"wifi_security",&p->security)>=0;
}
static int current_wifi(SceNetCtlInfo *info) {
    int state;
    if(sceNetCtlInetGetState(&state)<0 || state!=SCE_NETCTL_STATE_CONNECTED ||
       sceNetCtlInetGetInfo(SCE_NETCTL_INFO_GET_SSID,info)<0) return 0;
    info->ssid[32]=0;
    return info->ssid[0]!=0;
}
static int wifi_available(void) {
    int flight=1,enabled=0;
    return sceRegMgrGetKeyInt("/CONFIG/SYSTEM","flight_mode",&flight)>=0 && !flight &&
           sceRegMgrGetKeyInt("/CONFIG/NET","wifi_flag",&enabled)>=0 && enabled==1;
}
static int wait_wifi(unsigned ticket,int ticks) {
    for(int i=0;i<ticks;i++) {
        if(atomic_load(&stopping) || shadeWifi(ticket,NULL)<0) return 0;
        sceKernelDelayThread(100000);
    }
    return 1;
}
static void find_wifi(unsigned ticket,WifiList *list) {
    SavedWifi profiles[WIFI_SLOTS];
    SceNetCtlInfo info;
    int saved=0;
    for(int i=0;i<WIFI_SLOTS;i++) {
        if(saved_wifi(i+1,&profiles[i])) saved++;
        else profiles[i].name[0]=0;
    }
    int linked=current_wifi(&info);
    if(linked) {
        for(int i=0;i<WIFI_SLOTS;i++) {
            if(!same_ssid(info.ssid,profiles[i].name)) continue;
            list->connected=add_network(list,info.ssid,i+1);
            break;
        }
    }
    list->status=NET_UNSUPPORTED;
    if(!wlan.scan || !wlan.count || !wlan.entry || !wlan.connect_profile ||
       !wifi_available() || shadeWifi(ticket,NULL)<0) return;
    /* A scan must never drop the existing association to get a better list. */
    list->status=NET_BUSY;
    if(wlan.scan(NULL,0,NULL)<0 || !wait_wifi(ticket,16)) return;
    list->status=NET_PARTIAL;
    int n=wlan.count();
    for(int i=0;n<=0 && i<6;i++) {
        if(!wait_wifi(ticket,4)) return;
        n=wlan.count();
    }
    if(n<0) return;
    if(linked && !saved) { list->status=NET_NO_PROFILES; return; }
    if(n>16) n=16;
    list->status=NET_READY;
    for(int i=0;i<n;i++) {
        /* NetCtl's 0x60-byte result contains 32 SSID bytes at offset 24,
         * length at 60 and the wireless security mode at 64. */
        uint32_t record[64];
        sceClibMemset(record,0,sizeof record);
        if(wlan.entry(i,record)<0) { list->status=NET_PARTIAL; break; }
        unsigned length=record[15];
        char *name=(char *)record+24;
        if(!length || length>32) continue;
        name[length]=0;
        unsigned j=0;
        while(j<length && name[j]) j++;
        if(j!=length) continue;
        for(int k=0;k<WIFI_SLOTS;k++) {
            if(!same_ssid(name,profiles[k].name)) continue;
            /* Do not match a secured profile to an open AP of the same name. */
            if((profiles[k].security==0)!=(record[16]==0)) continue;
            add_network(list,name,k+1);
            break;
        }
    }
}
static int live_slot(const WifiList *list) {
    SceNetCtlInfo info;
    if(!current_wifi(&info)) return 0;
    for(int i=0;i<list->count;i++)
        if(same_ssid(info.ssid,list->rows[i].name)) return list->rows[i].slot;
    return -1; /* Another connection appeared while the list was open. */
}
static int valid_slot(const WifiList *list,int slot) {
    SavedWifi saved;
    for(int i=0;i<list->count;i++) {
        if(list->rows[i].slot==slot)
            return saved_wifi(slot,&saved) && same_ssid(saved.name,list->rows[i].name);
    }
    return 0;
}
static void connect_wifi(unsigned ticket,WifiList *list,int slot) {
    list->status=NET_FAILED;
    if(!wlan.connect_profile || !wifi_available() || !valid_slot(list,slot)) return;
    int previous=live_slot(list),state=-1;
    if(previous==slot) { list->status=NET_READY; list->connected=slot; return; }
    if(previous!=list->connected || previous<0 || shadeWifi(ticket,NULL)<0) return;
    if(previous) {
        /* Only a tap on a different saved row may end an active association.
         * Once switching, finish even if the panel has been dismissed. */
        if(!valid_slot(list,previous) || !wlan.disconnect || wlan.disconnect()<0) return;
        for(int i=0;i<20;i++) {
            if(sceNetCtlInetGetState(&state)>=0 && state==SCE_NETCTL_STATE_DISCONNECTED) break;
            sceKernelDelayThread(100000);
        }
    }
    list->connected=0;
    if(wifi_available() && valid_slot(list,slot) && wlan.connect_profile(slot)>=0) {
        for(int i=0;i<48 && !atomic_load(&stopping);i++) {
            sceKernelDelayThread(200000);
            int linked=live_slot(list);
            list->connected=linked>0?linked:0;
            if(linked==slot) { list->status=NET_READY; return; }
        }
    }
    /* Never replace a connection made elsewhere during a failed attempt. */
    if(previous && wifi_available() && valid_slot(list,previous) &&
       sceNetCtlInetGetState(&state)>=0 && state==SCE_NETCTL_STATE_DISCONNECTED)
        wlan.connect_profile(previous);
    int active=live_slot(list);
    list->connected=active>0?active:0;
}
static void wifi_command(unsigned packet) {
    static WifiList list;
    unsigned ticket=packet>>12,slot=(packet>>7)&31;
    if(shadeWifi(ticket,NULL)<0) return;
    wifi_api();
    if(!slot) {
        sceClibMemset(&list,0,sizeof list);
        find_wifi(ticket,&list);
    } else connect_wifi(ticket,&list,slot);
    shadeWifi(ticket,&list);
}
