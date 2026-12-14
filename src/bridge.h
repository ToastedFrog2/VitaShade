#pragma once
#include "wifi.h"
#include "music.h"
/* Shell -> kernel: time in local minutes (-1 if unknown), sound level and cap.
 * Reply: poll quickly while visible, plus optional absolute volume and commit. */
enum { ACTIVE=64, SAVE=128, LEVEL=63 };
int shadeExchange(int minutes,int volume,int cap);
int shadeFront(int count,int id,int x,int y);

/* A control request always names the desired state, never a blind toggle. */
enum { START_FTP=1, STOP_FTP, START_SSH, STOP_SSH, OPEN_SETTINGS, RELAUNCH,
       WIFI_ON, WIFI_OFF, BT_ON, BT_OFF, OPEN_MUSIC, POLL=64 };
int shadeServices(unsigned ip,int services,int port,int failed);
/* Service reply bits 7..11 select a saved slot (0 scans), 12..30 identify the request. */
int shadeWifi(unsigned ticket,const WifiList *result);
int shadeMusic(unsigned ticket,const MusicInfo *info);
int servicesThread(unsigned len,void *arg);
void stopServices(void);
