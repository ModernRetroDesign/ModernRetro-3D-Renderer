/* SPDX-License-Identifier: MIT. Original bare-metal PS1 game; shared original gameplay rules.
 * Gameplay, collision, camera, GTE projection and GP0 submission execute on the R3000A.
 * Coordinates are Q8, camera basis is Q10. Original direct hardware code, no BIOS services.
 */
typedef unsigned int u32; typedef int s32; typedef long long s64; typedef unsigned short u16; typedef unsigned char u8;
void* memcpy(void* destination,const void* source,unsigned count){
    volatile u8* d=(volatile u8*)destination;const volatile u8* s=(const volatile u8*)source;
    for(unsigned i=0;i<count;i++)d[i]=s[i];return destination;
}
#define REG(a) (*(volatile u32*)(a))
#define Q 256
#define N 10
typedef struct { s32 x,y,z,sx,sy,sz,yaw; u32 color,type,health,visible; } Object;
static Object objects[N]; static s32 sine[256];
static u32 frame,keys,oldkeys,collected,event,sequence; static s32 vy,cameraYaw,grounded,ax,ay,surface,cameraDistance;
static volatile u32* const task=(volatile u32*)0xa0004000;
static volatile u32* const telemetry=(volatile u32*)0xa0001000;
static volatile u32* const commands=(volatile u32*)0xa0020000;
static s32 right[3],up[3],forward[3],eye[3];
static const u8 indices[36]={0,2,1,1,2,3,4,5,6,5,7,6,0,1,4,1,5,4,2,6,3,3,6,7,0,4,2,2,4,6,1,3,5,3,7,5};
static s32 abs32(s32 x){return x<0?-x:x;}
static s32 clamp(s32 x,s32 lo,s32 hi){return x<lo?lo:x>hi?hi:x;}

#include "hardware.h"
static void init(void){
    for(s32 i=0;i<256;i++){
        s32 t=i&127,v=(16*t*(128-t)*1024)/(5*128*128-4*t*(128-t));sine[i]=i<128?v:-v;
    }
    objects[0]=(Object){0,-64,0,24*Q,128,24*Q,0,0x547b8fff,3,1,1};
    objects[1]=(Object){-12*Q,2*Q,0,Q,4*Q,24*Q,0,0x34495aff,3,1,1};
    objects[2]=(Object){12*Q,2*Q,0,Q,4*Q,24*Q,0,0x34495aff,3,1,1};
    objects[3]=(Object){0,2*Q,12*Q,24*Q,4*Q,Q,0,0x34495aff,3,1,1};
    objects[4]=(Object){3*Q,Q,2*Q,4*Q,2*Q,4*Q,0,0xc19a65ff,3,1,1};
    objects[5]=(Object){0,Q,0,Q,2*Q,Q,0,0x4ce3e0ff,0,5,1};
    objects[6]=(Object){-5*Q,Q,5*Q,Q,2*Q,Q,0,0xf0695aff,1,3,1};
    objects[7]=(Object){6*Q,Q,-4*Q,Q,2*Q,Q,0,0xc26ef5ff,5,3,1};
    objects[8]=(Object){3*Q,3*Q,2*Q,Q,Q,Q,0,0xffdc5eff,2,1,1};
    objects[9]=(Object){-4*Q,2*Q,-3*Q,2*Q,2*Q,2*Q,0,0x79af70ff,4,1,1};
    cameraYaw=128;cameraDistance=4;
    initHardware();
}
static void update(void){
    Object* p=&objects[5];event=0;
    if(keys&2)cameraYaw-=2;if(keys&1)cameraYaw+=2;
    if((keys&8)&&!(oldkeys&8))cameraDistance=clamp(cameraDistance-1,2,7);
    if((keys&4)&&!(oldkeys&4))cameraDistance=clamp(cameraDistance+1,2,7);
    if((keys&0x10)&&!(oldkeys&0x10)){p->x=0;p->y=Q;p->z=0;p->health=5;vy=0;}
    s32 dx=ax*2,dz=-ay*2;
    if(keys&0x100)dx+=120;if(keys&0x200)dx-=120;if(keys&0x800)dz-=120;if(keys&0x400)dz+=120;
    if(abs32(ax)<8&&!(keys&0x300))dx=0;if(abs32(ay)<8&&!(keys&0xc00))dz=0;
    if(!p->health)dx=dz=0;
    p->x=clamp(p->x+dx,-10*Q,10*Q);p->z=clamp(p->z+dz,-10*Q,10*Q);
    if(dx||dz)p->yaw=(dx>0?64:dx<0?192:dz>0?0:128);
    if((keys&0x8000)&&!(oldkeys&0x8000)&&grounded&&p->health){vy=130;grounded=0;event=1;sequence++;}
    s32 previousY=p->y;vy-=7;p->y+=vy;s32 floor=Q;
    if(p->x>Q/2&&p->x<5*Q+Q/2&&p->z>-Q/2&&p->z<4*Q+Q/2){
        if(previousY>=3*Q&&vy<=0)floor=3*Q;else if(p->y<3*Q){p->x-=dx;p->z-=dz;}
    }
    grounded=0;if(p->y<=floor){p->y=floor;vy=0;grounded=1;}
    surface=floor-Q;
    for(u32 i=6;i<=7;i++){
        Object* e=&objects[i];if(!e->health){e->visible=0;continue;}
        e->x+=(i==6?((frame/90)&1?14:-14):0);e->z+=(i==7?((frame/90)&1?16:-16):0);e->yaw=(frame/90)&1?0:128;
        if(abs32(e->x-p->x)<2*Q&&abs32(e->z-p->z)<2*Q&&abs32(e->y-p->y)<2*Q){
            if((keys&0x6000)&&!(oldkeys&0x6000)){e->health--;event=3;sequence++;}
            else if(frame%60==0&&p->health){p->health--;event=4;sequence++;}
        }
    }
    objects[8].yaw=(frame*2)&255;objects[9].yaw=frame&255;
    if(objects[8].visible&&abs32(p->x-objects[8].x)<Q&&abs32(p->z-objects[8].z)<Q&&abs32(p->y-objects[8].y)<2*Q){objects[8].visible=0;collected++;event=2;sequence++;}
}

#include "graphics.h"
void main(void){init();for(;;){frame++;pad();update();draw();}}
