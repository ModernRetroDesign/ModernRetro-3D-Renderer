/* SPDX-License-Identifier: MIT. Original bare-metal N64 game and graphics protocol.
 * Gameplay, collision, camera, projection and RDP submission execute on the VR4300.
 * Coordinates are Q8, camera basis is Q10. No console SDK or proprietary firmware.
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
static u32 cinematicId,cinematicTick,skipCount,dialogueId,completedCinematics;
static const char* const dialogueText[3]={"", "PILOT: THE SIGNAL IS CLEAR.", "GUIDE: RETURN TO THE DECK."};
static volatile u32* const telemetry=(volatile u32*)0xa0001000;
static volatile u32* const commands=(volatile u32*)0xa0020000;
static u32 commandWords; static s32 right[3],up[3],forward[3],eye[3];
static const u8 indices[36]={0,2,1,1,2,3,4,5,6,5,7,6,0,1,4,1,5,4,2,6,3,3,6,7,0,4,2,2,4,6,1,3,5,3,7,5};
/* RSP: load native command start/end from DMEM task; submit through DPC; halt. */
static const u32 microcode[8] __attribute__((aligned(8)))={0x8c080010,0x8c090014,0x40884000,0x40894800,0x0000000d,0,0,0};
static s32 abs32(s32 x){return x<0?-x:x;}
static s32 clamp(s32 x,s32 lo,s32 hi){return x<lo?lo:x>hi?hi:x;}
static void emit(u32 a,u32 b){commands[commandWords++]=a;commands[commandWords++]=b;}
static void dma(u32 local,u32 physical,u32 bytes){
    while(REG(0xa4040018)){} REG(0xa4040000)=local;REG(0xa4040004)=physical;
    REG(0xa4040008)=bytes-1;while(REG(0xa4040018)){}
}
static void pad(void){
    volatile u32* p=(volatile u32*)0xa0003000;
    for(u32 i=0;i<16;i++)p[i]=0;
    p[0]=0x01040100;p[1]=0x000000fe;p[15]=1;
    while(REG(0xa4800018)&3){} REG(0xa4800000)=0x3000;REG(0xa4800010)=0x1fc007c0;
    while(REG(0xa4800018)&3){} REG(0xa4800000)=0x3000;REG(0xa4800004)=0x1fc007c0;
    while(REG(0xa4800018)&3){}
    volatile u8* b=(volatile u8*)p;oldkeys=keys;keys=((u32)b[3]<<8)|b[4];
    ax=(signed char)b[5];ay=(signed char)b[6];
}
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
    objects[7]=(Object){6*Q,Q,-4*Q,Q,2*Q,Q,0,0xc26ef5ff,1,3,1};
    objects[8]=(Object){3*Q,3*Q,2*Q,Q,Q,Q,0,0xffdc5eff,2,1,1};
    objects[9]=(Object){-4*Q,2*Q,-3*Q,2*Q,2*Q,2*Q,0,0x79af70ff,4,1,1};
    cameraYaw=128;cameraDistance=4;
    REG(0xa4400000)=0x3202;REG(0xa4400004)=0x100000;REG(0xa4400008)=320;
    REG(0xa440000c)=2;REG(0xa4400014)=0x03e52239;REG(0xa4400018)=0x20d;
    REG(0xa440001c)=0xc15;REG(0xa4400020)=0x0c150c15;REG(0xa4400024)=0x006c02ec;
    REG(0xa4400028)=0x002501ff;REG(0xa440002c)=0x000e0204;
    REG(0xa4400030)=0x200;REG(0xa4400034)=0x400;
    dma(0x1000,(u32)microcode&0x1fffffff,sizeof(microcode));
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
typedef struct{s32 x,y,z,s,t;} Point;
typedef struct{Point a,b,c;s32 depth;u32 color,textured;} Triangle;
static Triangle triangles[256];static u32 triangleCount;
static Point project(s32 x,s32 y,s32 z){
    s32 d[3]={x-eye[0],y-eye[1],z-eye[2]},vx=0,vy_=0,vz=0;
    for(u32 j=0;j<3;j++){vx+=d[j]*right[j];vy_+=d[j]*up[j];vz+=d[j]*forward[j];}
    vx/=1024;vy_/=1024;vz/=1024;return(Point){vx,vy_,vz,0,0};
}
static s32 plane(Point p,u32 index){
    return index==0?p.z-64:index==1?2*p.z-3*p.x:index==2?2*p.z+3*p.x:index==3?p.z-2*p.y:index==4?p.z+2*p.y:100*Q-p.z;
}
static Point intersection(Point a,Point b,s32 da,s32 db){
    s32 t=da*4096/(da-db);
    return(Point){a.x+(b.x-a.x)*t/4096,a.y+(b.y-a.y)*t/4096,a.z+(b.z-a.z)*t/4096,
        a.s+(b.s-a.s)*t/4096,a.t+(b.t-a.t)*t/4096};
}
static void assemble(Point a,Point b,Point c,u32 color,u32 textured){
    Point first[12],second[12];first[0]=a;first[1]=b;first[2]=c;u32 count=3;
    for(u32 p=0;p<6&&count;p++){
        u32 written=0;Point previous=first[count-1];s32 dp=plane(previous,p);
        for(u32 i=0;i<count;i++){
            Point current=first[i];s32 dc=plane(current,p);
            if((dp>=0)!=(dc>=0))second[written++]=intersection(previous,current,dp,dc);
            if(dc>=0)second[written++]=current;
            previous=current;dp=dc;
        }
        count=written;for(u32 i=0;i<count;i++)first[i]=second[i];
    }
    for(u32 i=0;i<count;i++){
        first[i].x=160+first[i].x*240/first[i].z;first[i].y=120-first[i].y*240/first[i].z;
    }
    for(u32 i=1;i+1<count;i++){
        if(triangleCount>=256){task[27]=1;return;}
        triangles[triangleCount++]=(Triangle){first[0],first[i],first[i+1],(first[0].z+first[i].z+first[i+1].z)/3,color,textured};
    }
}
static void packet(void){
    for(u32 i=0;i<1024;i++)task[i]=0;
    s32 s=sine[cameraYaw&255],c=sine[(cameraYaw+64)&255];
    right[0]=-c;right[1]=0;right[2]=s;up[0]=s/2;up[1]=887;up[2]=c/2;
    forward[0]=s*887/1024;forward[1]=-512;forward[2]=c*887/1024;
    Object* p=&objects[5];s32 target[3]={p->x,p->y,p->z};
    for(u32 j=0;j<3;j++)eye[j]=target[j]-forward[j]*cameraDistance;
    task[0]=0x4d525239;task[1]=1;task[2]=frame;task[3]=N;task[6]=0;task[7]=0x00080008;
    for(u32 j=0;j<3;j++){task[8+j]=eye[j];task[12+j]=target[j];task[16+j]=right[j];task[19+j]=up[j];task[22+j]=forward[j];}
    task[11]=cameraYaw&255;task[15]=240;task[25]=64;task[26]=100*Q;task[28]=event;task[29]=sequence;task[30]=frame;
    for(u32 j=0;j<8;j++){task[900+j*3]=(j&1?128:-128);task[901+j*3]=(j&2?128:-128);task[902+j*3]=(j&4?128:-128);}
    triangleCount=0;
    for(u32 i=0;i<N;i++){
        Object* o=&objects[i];volatile u32* d=task+32+i*64;
        d[0]=i+1;d[1]=o->type;d[2]=o->x;d[3]=o->y;d[4]=o->z;d[5]=o->sx;d[6]=o->sy;d[7]=o->sz;
        d[8]=o->yaw;d[9]=o->color;d[10]=o->visible;d[11]=o->health;
        Point v[8];s32 sn=sine[o->yaw&255],cs=sine[(o->yaw+64)&255];
        for(u32 j=0;j<8;j++){
            s32 x=(s32)task[900+j*3]*o->sx/256,y=(s32)task[901+j*3]*o->sy/256,z=(s32)task[902+j*3]*o->sz/256;
            s32 wx=o->x+(x*cs+z*sn)/1024,wy=o->y+y,wz=o->z+(-x*sn+z*cs)/1024;
            d[16+j*3]=wx;d[17+j*3]=wy;d[18+j*3]=wz;
            v[j]=project((s32)d[16+j*3],(s32)d[17+j*3],(s32)d[18+j*3]);
        }
        if(!o->visible)continue;
        for(u32 j=0;j<12;j++){
            Point a=v[indices[j*3]],b=v[indices[j*3+1]],c_=v[indices[j*3+2]];
            a.s=0;a.t=0;b.s=7*32;b.t=0;c_.s=0;c_.t=7*32;
            u32 rgb=o->color,light=j<4?180:j<8?255:215;
            rgb=(((rgb>>24)*light/255)<<24)|((((rgb>>16)&255)*light/255)<<16)|((((rgb>>8)&255)*light/255)<<8)|255;
            assemble(a,b,c_,rgb,i==9);
        }
    }
    volatile u8* topo=(volatile u8*)(task+800);for(u32 i=0;i<36;i++)topo[i]=indices[i];
    volatile u16* tex=(volatile u16*)(task+832);
    for(u32 y=0;y<8;y++)for(u32 x=0;x<8;x++)tex[y*8+x]=((x^y)&1)?0xfbc1:0x5421;
}
static void triangle(Triangle t){
    if(commandWords+36>8192){task[27]=1;return;}
    Point a=t.a,b=t.b,c=t.c,tmp;
    if(a.y>b.y){tmp=a;a=b;b=tmp;}if(b.y>c.y){tmp=b;b=c;c=tmp;}if(a.y>b.y){tmp=a;a=b;b=tmp;}
    if(c.y==a.y)return;
    s32 major=(c.x-a.x)*65536/(c.y-a.y),upper=b.y==a.y?0:(b.x-a.x)*65536/(b.y-a.y),lower=c.y==b.y?0:(c.x-b.x)*65536/(c.y-b.y);
    s32 middle=a.x*65536+major*(b.y-a.y);u32 left=middle<b.x*65536;
    emit(0x27000000,0);
    if(t.textured)emit(0x3cffffff,0xfffcf67b); // Direct TEXEL0 RGB, primitive alpha.
    else emit(0x3cffffff,0xfffdf6fb);
    emit(0xfa000000,t.color);
    emit((t.textured?0x0b000000:0x09000000)|(left<<23)|((c.y*4)&0x3fff),(((b.y*4)&0x3fff)<<16)|((a.y*4)&0x3fff));
    emit((u32)(b.x*65536),(u32)lower);emit((u32)(a.x*65536),(u32)major);emit((u32)(a.x*65536),(u32)upper);
    s32 za=clamp(65535-64*65535/a.z,0,65535),zb=clamp(65535-64*65535/b.z,0,65535),zc=clamp(65535-64*65535/c.z,0,65535);
    s32 area=(b.x-a.x)*(c.y-a.y)-(c.x-a.x)*(b.y-a.y);
    if(t.textured){
        s32 sx=area?(((b.s-a.s)*(c.y-a.y)-(c.s-a.s)*(b.y-a.y))*256)/area:0;
        s32 tx=area?(((b.t-a.t)*(c.y-a.y)-(c.t-a.t)*(b.y-a.y))*256)/area:0;
        s32 sy=area?(((b.x-a.x)*(c.s-a.s)-(c.x-a.x)*(b.s-a.s))*256)/area:0;
        s32 ty=area?(((b.x-a.x)*(c.t-a.t)-(c.x-a.x)*(b.t-a.t))*256)/area:0;
        s32 se=sy+(s32)(((s64)sx*major)>>16),te=ty+(s32)(((s64)tx*major)>>16);
        u32 ds=(u32)sx<<8,dt=(u32)tx<<8,de=(u32)se<<8,df=(u32)te<<8,dy=(u32)sy<<8,dv=(u32)ty<<8;
        emit(((u32)a.s<<16)|((u32)a.t&65535),0);
        emit((ds&0xffff0000)|(dt>>16),0);emit(0,0);
        emit((ds<<16)|(dt&65535),0);
        emit((de&0xffff0000)|(df>>16),0);emit((dy&0xffff0000)|(dv>>16),0);
        emit((de<<16)|(df&65535),0);emit((dy<<16)|(dv&65535),0);
    }
    s32 zx=area?((zb-za)*(c.y-a.y)-(zc-za)*(b.y-a.y))/area:0;
    s32 zy=area?((b.x-a.x)*(zc-za)-(c.x-a.x)*(zb-za))/area:0;
    s32 ze=zy+(s32)(((s64)zx*major)>>16);
    emit((u32)za<<15,(u32)zx<<15);emit((u32)ze<<15,(u32)zy<<15);
}
/* New original game variant: these native scripts, transforms and dialogue
 * execute only on the VR4300. No renderer writes the state. */
static void cinematicUpdate(void){
    event=0; // Source script clears transient gameplay events while directing its own scene.
    if(!cinematicId){
        if((keys&0x1000)&&!(oldkeys&0x1000)){cinematicId=1;cinematicTick=0;dialogueId=1;}
        else update();
        return;
    }
    if((keys&0x4000)&&!(oldkeys&0x4000)){skipCount++;cinematicId=0;dialogueId=0;completedCinematics++;update();return;}
    if(cinematicTick>=180){cinematicId=0;dialogueId=0;completedCinematics++;update();return;}
    Object* p=&objects[5];
    p->x=-4*Q+(s32)cinematicTick*8*Q/180;p->y=Q;p->z=0;p->yaw=64;
    vy=0;grounded=1;ax=24;ay=0;cameraYaw=128+(s32)cinematicTick/3;cameraDistance=4;
    dialogueId=cinematicTick<90?1:2;cinematicTick++;
}
static void draw(void){
    u32 fb=(frame&1)?0x130000:0x100000;commandWords=0;
    emit(0x3e000000,0x160000);emit(0x3f10013f,0x160000);
    emit(0x2d000000,(320*4<<12)|(240*4));emit(0x2f300000,0);
    emit(0x37000000,0xfffcfffc);emit(0x36000000|(319*4<<12)|(239*4),0);emit(0x27000000,0);
    emit(0x3f10013f,fb);
    emit(0x37000000,0x18c718c7);emit(0x36000000|(319*4<<12)|(239*4),0);
    // Enable RGB texture math in both cycles; sample_quad remains off for point sampling.
    emit(0x27000000,0);emit(0x2f000c00,0x30);emit(0x3f10013f,fb);emit(0x3cffffff,0xfffdf6fb);
    emit(0x3d100000,0x4d00);emit(0x35100000,0x07000000);emit(0x26000000,0);
    emit(0x33000000,0x07000000|(63<<12)|1024);emit(0x27000000,0);
    emit(0x35100400,0x0008c230);emit(0x32000000,(7*4<<12)|(7*4));emit(0x27000000,0);
    for(u32 i=1;i<triangleCount;i++){Triangle t=triangles[i];u32 j=i;while(j&&triangles[j-1].depth<t.depth){triangles[j]=triangles[j-1];j--;}triangles[j]=t;}
    for(u32 i=0;i<triangleCount;i++)triangle(triangles[i]);
    emit(0x29000000,0);task[4]=0x20000;task[5]=0x20000+commandWords*4;
    REG(0xa4300000)=0x800;dma(0,0x4000,4096);REG(0xa4080000)=0;REG(0xa4040010)=5;
    while(!(REG(0xa4300008)&0x20)){}
    while(REG(0xa4400010)<480){} REG(0xa4400004)=fb;
    telemetry[0]=0x4d525239;telemetry[1]=1;telemetry[2]=frame;telemetry[3]=collected;
    telemetry[4]=keys;telemetry[5]=ax;telemetry[6]=ay;telemetry[7]=grounded;telemetry[8]=event;telemetry[9]=sequence;
    telemetry[11]=1;telemetry[12]=N;
    telemetry[13]=surface;telemetry[14]=vy;
    telemetry[15]=!objects[5].health?6:event==3?4:event==4?5:!grounded?(vy>0?2:3):(abs32(ax)>=8||abs32(ay)>=8||(keys&0xf00))?1:0;
    for(u32 j=0;j<3;j++){telemetry[16+j]=eye[j];telemetry[19+j]=j==0?objects[5].x:j==1?objects[5].y:objects[5].z;}
    telemetry[22]=240;telemetry[23]=64;telemetry[24]=100*Q;telemetry[25]=cameraYaw&255;
    for(u32 i=0;i<N;i++){volatile u32* d=telemetry+32+i*16;Object* o=&objects[i];d[0]=i+1;d[1]=o->x;d[2]=o->y;d[3]=o->z;d[4]=o->yaw;d[5]=o->health;d[6]=o->visible;}
    telemetry[26]=cinematicId;telemetry[27]=cinematicTick;telemetry[28]=skipCount;
    telemetry[29]=dialogueId;telemetry[30]=completedCinematics;telemetry[31]=0x434d3232;
    volatile u8* text=(volatile u8*)(telemetry+192);const char* message=dialogueText[dialogueId];u32 ended=0;
    for(u32 i=0;i<32;i++){u8 value=ended?0:(u8)message[i];if(!value)ended=1;text[i]=value;}
    telemetry[10]=frame;while(REG(0xa4400010)>=480){}
}
void game(void){init();for(;;){frame++;pad();cinematicUpdate();packet();draw();}}
