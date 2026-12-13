#pragma once
#include "bridge.h"
/* Use the shell's wireless controls as well as the stored switches. */
extern int sceWlanSetConfiguration(int enabled);
extern int sceBtSetConfiguration(int enabled);
static int set_radio(int cmd) {
    if(cmd<WIFI_ON || cmd>BT_OFF) return -1;
    int wifi=cmd==WIFI_ON || cmd==WIFI_OFF;
    int on=cmd==WIFI_ON || cmd==BT_ON;
    const char *section=wifi?"/CONFIG/NET":"/CONFIG/BT";
    const char *key=wifi?"wifi_flag":"bt_enable";
    int flight=-1,old=-1,value=-1;
    if(sceRegMgrGetKeyInt("/CONFIG/SYSTEM","flight_mode",&flight)<0 || flight ||
       sceRegMgrGetKeyInt(section,key,&old)<0 || (unsigned)old>1) return -1;
    if(old==on) return 0;
    if(sceRegMgrSetKeyInt(section,key,on)<0) return -1;
    if(sceRegMgrGetKeyInt(section,key,&value)<0) {
        sceRegMgrSetKeyInt(section,key,old);
        return -1;
    }
    if(value!=on) return -1;
    int rc=wifi?sceWlanSetConfiguration(on):sceBtSetConfiguration(on);
    if(rc<0) sceRegMgrSetKeyInt(section,key,old);
    return rc;
}
