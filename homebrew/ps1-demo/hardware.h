/* Original PS1 hardware routines. Serial digital controller, GP0 and GTE. */
#define GP0 REG(0x1f801810)
#define GP1 REG(0x1f801814)
#define RH(a) (*(volatile u16*)(a))
#define RB(a) (*(volatile u8*)(a))
static u32 padBits;
static void delay(void){ for(volatile u32 i=0;i<100;i++){} }
static u32 exchange(u32 value){
    RB(0x1f801040)=value;
    while(!(RH(0x1f801044)&2)){}
    u32 out=RB(0x1f801040);delay();return out;
}
static void pad(void){
    RH(0x1f80104a)=0;RH(0x1f801048)=0x000d;RH(0x1f80104e)=0x88;RH(0x1f80104a)=3;
    exchange(1);u32 id=exchange(0x42);exchange(0);
    u32 lo=exchange(0),hi=exchange(0);RH(0x1f80104a)=0;
    padBits=id==0x41?((~(lo|(hi<<8)))&0xffff):0;
    oldkeys=keys;keys=0;ax=ay=0;
    if(padBits&(1<<5))keys|=0x100;if(padBits&(1<<7))keys|=0x200;
    if(padBits&(1<<4))keys|=0x800;if(padBits&(1<<6))keys|=0x400;
    if(padBits&(1<<14))keys|=0x8000; /* Cross: jump */
    if(padBits&((1<<13)|(1<<15)))keys|=0x4000; /* Circle/Square: attack */
    if(padBits&(1<<10))keys|=2;if(padBits&(1<<11))keys|=1;
    if(padBits&(1<<8))keys|=8;if(padBits&(1<<9))keys|=4;
    if(padBits&(1<<3))keys|=0x10;
}
static void upload(u32 x,u32 y,u32 w,u32 h,const u16* pixels){
    GP0=0xa0000000;GP0=x|(y<<16);GP0=w|(h<<16);
    for(u32 i=0;i<w*h;i+=2)GP0=pixels[i]|((u32)pixels[i+1]<<16);
}
static void initHardware(void){
    for(u32 i=0;i<256;i++)telemetry[i]=0;
    GP1=0;GP1=0x08000001;GP1=0x06c60260;GP1=0x07040010;GP1=0x05000000;
    GP0=0xe1000400;GP0=0xe3000000;GP0=0xe403bd3f;GP0=0xe5000000;GP0=0xe6000000;
    GP1=0x03000000;
    u16 direct[64],robot[64],indexed4[16],indexed8[32],palette[256];
    for(u32 y=0;y<8;y++)for(u32 x=0;x<8;x++)direct[y*8+x]=((x^y)&1)?0x1bff:0x5d24;
    for(u32 i=0;i<16;i++)indexed4[i]=0x1212;
    for(u32 i=0;i<32;i++)indexed8[i]=0x0201;
    for(u32 i=0;i<256;i++)palette[i]=i?((i&1)?0x03ff:0x7c1f):0;
    for(u32 y=0;y<8;y++)for(u32 x=0;x<8;x++)robot[y*8+x]=(y==2&&(x==2||x==5))?0x8000:(y==5&&x>1&&x<6)?0x0210:0x7349;
    upload(640,0,8,8,direct);upload(704,0,2,8,indexed4);upload(768,0,4,8,indexed8);upload(0,480,256,1,palette);
    upload(832,0,8,8,robot);
}
/* GTE uses Q12 rotation, integer translation and signed 16-bit input. */
/* LLVM's assembler feature table rejects CTC2 on this target. Encode the
 * R3000A COP2/rs=6/rt=8/rd=reg instruction explicitly; only t0 is clobbered. */
#define CTC(reg,value) __asm__ volatile("move $8, %0\n .word (0x48c80000 | (" #reg " << 11))\n nop\n nop" : : "r"(value) : "$8")
static void viewMatrix(void){
    s32 rows[9]={right[0]*4,right[1]*4,right[2]*4,-up[0]*4,-up[1]*4,-up[2]*4,forward[0]*4,forward[1]*4,forward[2]*4};
    CTC(0,(rows[0]&65535)|(rows[1]<<16));CTC(1,(rows[2]&65535)|(rows[3]<<16));
    CTC(2,(rows[4]&65535)|(rows[5]<<16));CTC(3,(rows[6]&65535)|(rows[7]<<16));CTC(4,rows[8]);
    s32 tx=0,ty=0,tz=0;
    for(u32 j=0;j<3;j++){tx-=right[j]*eye[j];ty+=up[j]*eye[j];tz-=forward[j]*eye[j];}
    CTC(5,tx/8192);CTC(6,ty/8192);CTC(7,tz/8192);
    CTC(24,160<<16);CTC(25,120<<16);CTC(26,240);
}
static u32 transform(s32 x,s32 y,s32 z,u32* depth){
    u32 xy=((u32)(x/8)&65535)|((u32)(y/8)<<16),zz=(u32)(z/8),screen,sz;
    __asm__ volatile("mtc2 %2, $0\n mtc2 %3, $1\n nop\n nop\n .word 0x4a180001\n nop\n nop\n mfc2 %0, $14\n mfc2 %1, $19\n nop"
        : "=r"(screen),"=r"(sz):"r"(xy),"r"(zz));
    *depth=sz;return screen;
}
static void tripleFixture(void){
    /* Three distinct COP2 inputs; output FIFO tested independently of world IDs. */
    u32 a=(32u<<16)|0xffe0u,b=(32u<<16)|32u,c=(64u<<16),z=128;
    __asm__ volatile("mtc2 %0, $0\n mtc2 %3, $1\n mtc2 %1, $2\n mtc2 %3, $3\n mtc2 %2, $4\n mtc2 %3, $5\n nop\n nop\n .word 0x4a280030\n nop\n nop"
        : : "r"(a),"r"(b),"r"(c),"r"(z));
}

