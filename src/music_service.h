#pragma once
/* SceShellSvc music IPC layout reference
 * https://github.com/rodingley/startscreenmusic_vita/blob/main/src/main.cpp
 * Resolve the optional player on the shell worker, never from a frame hook. */
typedef struct { const void *bytes; uint32_t size; } PlayerInput;
typedef struct { void *bytes; uint32_t capacity,used; } PlayerOutput;
typedef int (*PlayerInvoke)(void *,uint32_t,const PlayerInput *,uint32_t,
                            int32_t *,PlayerOutput *,uint32_t);
typedef struct { PlayerInvoke *methods; } Player;
typedef Player *(*GetPlayer)(void);

static Player *player_service(void) {
    static GetPlayer get;
    if(!get) {
        uintptr_t addr=0;
        if(taiGetModuleExportFunc("SceShellSvc",0x773242c7,0xb31e7f1c,&addr)<0 &&
           taiGetModuleExportFunc("SceShellUtil",0x773242c7,0xb31e7f1c,&addr)<0) return NULL;
        get=(GetPlayer)addr;
    }
    return get?get():NULL;
}
static int player_call(Player *p,unsigned method,unsigned action,void *out,unsigned size) {
    if(!p || !p->methods || !p->methods[5]) return -1;
    uint32_t client[]={0,1,8},request[]={action,0};
    PlayerInput args[]={{request,sizeof request},{client,sizeof client}};
    PlayerOutput result={out,size,0};
    int32_t status=-1;
    int rc=p->methods[5](p,method,args+!action,action?2:1,&status,out?&result:NULL,!!out);
    return rc==0?status:-1;
}
static void song_field(char *dest,const uint8_t *source,unsigned capacity) {
    unsigned n=0;
    for(unsigned i=0;i<1024 && source[i] && n+1<capacity;i++) {
        uint8_t c=source[i];
        if((c&0xc0)==0x80) continue;
        dest[n++]=c>=32 && c<=126?c:'?';
    }
    dest[n]=0;
}
static void music_command(unsigned ticket,int cmd) {
    if(shadeMusic(ticket,NULL)<0) return;
    Player *p=player_service();
    MusicInfo m;
    uint32_t st[28];
    sceClibMemset(&m,0,sizeof m);
    sceClibMemset(st,0,sizeof st);
    m.state=MUSIC_UNAVAILABLE;
    if(player_call(p,0x30007,0,st,sizeof st)>=0) {
        m.state=(st[4]==1 || st[4]==2)?st[4]:MUSIC_EMPTY;
        if(has_track(&m)) {
            if(cmd!=READ_PLAYER && shadeMusic(ticket,NULL)==0 &&
               !(cmd==PLAY_TRACK && m.state==MUSIC_PLAYING) &&
               !(cmd==PAUSE_TRACK && m.state==MUSIC_PAUSED)) {
                unsigned action=cmd==PLAY_TRACK?1:cmd==PAUSE_TRACK?2:cmd==NEXT_TRACK?3:4;
                if(player_call(p,0x30006,action,NULL,0)<0) m.state=MUSIC_UNAVAILABLE;
                else if(player_call(p,0x30007,0,st,sizeof st)>=0)
                    m.state=(st[4]==1 || st[4]==2)?st[4]:MUSIC_EMPTY;
            }
            if(has_track(&m)) {
                static uint32_t metadata[0x1810/4];
                sceClibMemset(metadata,0,sizeof metadata);
                m.position=st[11]/1000;
                if(player_call(p,0x3001b,0,metadata,sizeof metadata)>=0) {
                    m.duration=metadata[2]/1000;
                    song_field(m.title,(uint8_t *)metadata+0xc,sizeof m.title);
                    song_field(m.artist,(uint8_t *)metadata+0x100c,sizeof m.artist);
                }
                sceClibMemset(metadata,0,sizeof metadata);
            }
        }
    }
    shadeMusic(ticket,&m);
}
