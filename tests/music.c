#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "bridge.h"
static int taiGetModuleExportFunc(const char *,uint32_t,uint32_t,uintptr_t *);
#define sceClibMemset memset
#include "music_service.h"

static unsigned state,action,reads;
static MusicInfo observed;
static int invoke(void *p,uint32_t method,const PlayerInput *in,uint32_t count,
                  int32_t *result,PlayerOutput *out,uint32_t outputs) {
    assert(p && count>0 && in[count-1].size==12);
    const uint32_t *client=in[count-1].bytes;
    assert(!client[0] && client[1]==1 && client[2]==8);
    *result=0;
    if(method==0x30006) {
        assert(count==2 && in[0].size==8 && !out && !outputs);
        action=*(const uint32_t *)in[0].bytes;
        if(action<3) state=action;
        return 0;
    }
    assert(count==1 && outputs==1);
    uint32_t *data=out->bytes;
    if(method==0x30007) {
        assert(out->capacity==112);
        ++reads;
        data[4]=state;
        data[11]=12817;
    } else {
        assert(method==0x3001b && out->capacity==0x1810);
        data[2]=183000;
        memset(data+3,'A',1024);
        strcpy((char *)data+0x100c,"Studio");
    }
    return 0;
}
static Player *mock_player(void) {
    static PlayerInvoke methods[]={[5]=invoke};
    static Player mock={methods};
    return &mock;
}
static int taiGetModuleExportFunc(const char *name,uint32_t lib,uint32_t nid,uintptr_t *out) {
    assert(lib==0x773242c7 && nid==0xb31e7f1c);
    if(strcmp(name,"SceShellUtil")) return -1;
    *out=(uintptr_t)mock_player;
    return 0;
}
int shadeMusic(unsigned ticket,const MusicInfo *info) {
    if(ticket!=1) return -1;
    if(info) observed=*info;
    return 0;
}
int main(void) {
    music_command(2,PLAY_TRACK); assert(!reads && !action);
    music_command(1,PLAY_TRACK); assert(observed.state==MUSIC_EMPTY && !action);
    state=1;
    music_command(1,READ_PLAYER);
    assert(observed.state==MUSIC_PLAYING && observed.duration==183 && observed.position==12);
    assert(strlen(observed.title)==63 && !strcmp(observed.artist,"Studio"));
    music_command(1,PLAY_TRACK); assert(!action);
    music_command(1,PAUSE_TRACK); assert(action==2 && observed.state==MUSIC_PAUSED);
    music_command(1,PLAY_TRACK); assert(action==1 && observed.state==MUSIC_PLAYING);
    music_command(1,NEXT_TRACK); assert(action==3);
    music_command(1,PREVIOUS_TRACK); assert(action==4);
    puts("PASS: simulated player, empty queue, playback, metadata limits, stale requests");
}
