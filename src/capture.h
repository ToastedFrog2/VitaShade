#pragma once
#include <vitasdkkern.h>
#include <psp2kern/kernel/sysmem/memtype.h>
#include <stdatomic.h>

/* Only one capture may own the scratch block. Frame submission does no file I/O. */
enum { EMPTY, REQUESTED, COPYING, COPIED, FAILED };
static atomic_int capture_state;
static SceUID image_block=-1;
static uint32_t *image;
static unsigned image_w,image_h,requested_at;
static void release_image(void) {
    if(image_block>=0) ksceKernelFreeMemBlock(image_block);
    image_block=-1;
    image=NULL;
    atomic_store(&capture_state,EMPTY);
}
static int request_image(unsigned now) {
    if(atomic_load(&capture_state)!=EMPTY) return -1;
    image_block=ksceKernelAllocMemBlock("ShadeCapture",SCE_KERNEL_MEMBLOCK_TYPE_KERNEL_RW,0x200000,NULL);
    if(image_block<0 || ksceKernelGetMemBlockBase(image_block,(void **)&image)<0) {
        release_image(); return -1;
    }
    requested_at=now;
    atomic_store(&capture_state,REQUESTED);
    return 0;
}
static void copy_image(const SceDisplayFrameBuf *fb) {
    int pending=REQUESTED;
    if(!atomic_compare_exchange_strong(&capture_state,&pending,COPYING)) return;
    image_w=fb->width;
    image_h=fb->height;
    for(unsigned i=0;i<image_h;i++) {
        if(ksceKernelCopyFromUser(image+i*image_w,(uint32_t *)fb->base+i*fb->pitch,4*image_w)<0) {
            atomic_store(&capture_state,FAILED); return;
        }
    }
    atomic_store(&capture_state,COPIED);
}
static int save_image(void) {
    char path[68];
    unsigned size=image_w*image_h*4;
    /* Top-down, uncompressed 32-bit Windows bitmap. */
    uint8_t hdr[54]={'B','M',[10]=54,[14]=40,[26]=1,[28]=32};
    unsigned bytes=size+54,negative=0u-image_h;
    memcpy(hdr+2,&bytes,4); memcpy(hdr+18,&image_w,4); memcpy(hdr+22,&negative,4);
    for(unsigned i=0;i<image_w*image_h;i++) {
        uint32_t c=image[i];
        image[i]=((c&255)<<16)|(c&0xff00)|((c>>16)&255)|0xff000000;
    }
    ksceIoMkdir("ux0:data",0777);
    snprintf(path,sizeof path,"ux0:data/VitaShade-%08x.bmp",ksceKernelGetSystemTimeLow());
    int fd=ksceIoOpen(path,SCE_O_WRONLY|SCE_O_CREAT|SCE_O_EXCL,0666);
    if(fd<0) return -1;
    int ok=ksceIoWrite(fd,hdr,sizeof hdr)==sizeof hdr && ksceIoWrite(fd,image,size)==(int)size;
    ksceIoClose(fd);
    if(!ok) ksceIoRemove(path);
    return ok?1:-1;
}
static int finish_image(unsigned now) {
    int state=atomic_load(&capture_state);
    if(state==REQUESTED && now-requested_at>2500 && atomic_compare_exchange_strong(&capture_state,&state,FAILED))
        state=FAILED;
    if(state!=COPIED && state!=FAILED) return 0;
    int result=state==COPIED?save_image():-1;
    release_image();
    return result;
}
