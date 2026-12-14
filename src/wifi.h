#pragma once
#include <stdint.h>

/* Only profile numbers and names cross the shell boundary. No access keys. */
enum { WIFI_SLOTS=30, WIFI_RESULTS=17, WIFI_ROWS=3 };
enum { NET_IDLE, NET_SEARCH, NET_READY, NET_JOINING, NET_FAILED, NET_PARTIAL, NET_TIMEOUT, NET_UNSUPPORTED, NET_NO_PROFILES, NET_BUSY };
typedef struct {
    char name[33];
    uint8_t slot;
} WifiRow;
typedef struct {
    int count, connected, status;
    WifiRow rows[WIFI_RESULTS];
} WifiList;
typedef struct {
    int count, connected, status, start, joining;
    WifiRow rows[WIFI_ROWS];
} WifiPage;
static inline int same_ssid(const char *a,const char *b) {
    if(!a[0]) return 0;
    for(int i=0;i<32;i++) {
        if(a[i]!=b[i]) return 0;
        if(!a[i]) return 1;
    }
    return 1;
}
static inline int add_network(WifiList *list,const char *name,int slot) {
    if(!name[0] || slot<1 || slot>WIFI_SLOTS || list->count>=WIFI_RESULTS) return 0;
    for(int i=0;i<list->count;i++)
        if(same_ssid(name,list->rows[i].name)) return list->rows[i].slot;
    WifiRow *row=&list->rows[list->count++];
    row->slot=slot;
    int i=0;
    while(i<32 && name[i]) { row->name[i]=name[i]; i++; }
    row->name[i]=0;
    return slot;
}
