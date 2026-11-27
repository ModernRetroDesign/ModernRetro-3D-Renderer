/* SPDX-License-Identifier: MIT
 * Original bare-metal PS1 card/input fixture. All serial bus activity, card
 * file allocation, loading, checksums and button actions run on the R3000A.
 * No BIOS calls, borrowed game data, emulator state API or host RAM writes.
 */
typedef unsigned int u32;
typedef unsigned short u16;
typedef unsigned char u8;
#ifndef MRR_CARD_PORT
#define MRR_CARD_PORT 0
#endif
#define R32(a) (*(volatile u32*)(a))
#define R16(a) (*(volatile u16*)(a))
#define R8(a) (*(volatile u8*)(a))
#define GP0 R32(0x1f801810)
#define GP1 R32(0x1f801814)
static volatile u32* const report=(volatile u32*)0xa0001000;
static u8 sector[128];
static u32 progress,loaded,saves,errors,oldPad;
static void delay(void){for(volatile u32 i=0;i<120;i++) {}}
static u8 exchange(u8 value){
    R8(0x1f801040)=value;
    for(u32 guard=0;guard<100000;guard++)if(R16(0x1f801044)&2){u8 out=R8(0x1f801040);delay();return out;}
    errors++;return 0xff;
}
static void selectPort(u32 port){
    R16(0x1f80104a)=0;R16(0x1f801048)=0x000d;R16(0x1f80104e)=0x88;
    R16(0x1f80104a)=3|(port?0x2000:0);
}
static u32 pad(u32 port){
    selectPort(port);exchange(1);u8 id=exchange(0x42);exchange(0);
    u32 low=exchange(0),high=exchange(0);R16(0x1f80104a)=0;
    return id==0x41?(~(low|(high<<8)))&0xffff:0;
}
static u32 readSector(u32 address){
    selectPort(MRR_CARD_PORT);exchange(0x81);exchange('R');
    u32 valid=exchange(0)==0x5a;valid&=exchange(0)==0x5d;
    exchange(address>>8);exchange(address);
    valid&=exchange(0)==0x5c;valid&=exchange(0)==0x5d;
    valid&=exchange(0)==(u8)(address>>8);valid&=exchange(0)==(u8)address;
    u8 checksum=(address>>8)^address;
    for(u32 i=0;i<128;i++){sector[i]=exchange(0);checksum^=sector[i];}
    valid&=exchange(0)==checksum;valid&=exchange(0)=='G';R16(0x1f80104a)=0;
    return valid;
}
static u32 writeSector(u32 address){
    selectPort(MRR_CARD_PORT);exchange(0x81);exchange('W');
    u32 valid=exchange(0)==0x5a;valid&=exchange(0)==0x5d;
    exchange(address>>8);exchange(address);u8 checksum=(address>>8)^address;
    for(u32 i=0;i<128;i++){exchange(sector[i]);checksum^=sector[i];}
    exchange(checksum);valid&=exchange(0)==0x5c;valid&=exchange(0)==0x5d;
    valid&=exchange(0)=='G';R16(0x1f80104a)=0;return valid;
}
static void clearSector(void){for(u32 i=0;i<128;i++)sector[i]=0;}
static void save(void){
    clearSector();sector[0]='S';sector[1]='C';sector[2]=0x11;sector[3]=1;
    const char title[]="MRR26 Original Progress";
    for(u32 i=0;i<sizeof(title)-1;i++)sector[4+i]=title[i];
    if(!writeSector(64)){errors++;return;}
    clearSector();sector[0]='M';sector[1]='2';sector[2]='6';sector[3]=1;
    for(u32 i=0;i<4;i++)sector[4+i]=progress>>(i*8);
    for(u32 i=0;i<127;i++)sector[127]^=sector[i];
    if(!writeSector(65)){errors++;return;}
    clearSector();sector[0]=0x51;sector[5]=0x20;sector[8]=sector[9]=0xff;
    const char filename[]="MRR26-PROGRESS";
    for(u32 i=0;i<sizeof(filename)-1;i++)sector[10+i]=filename[i];
    for(u32 i=0;i<127;i++)sector[127]^=sector[i];
    if(!writeSector(1)){errors++;return;}saves++;
}
static void draw(void){
    GP0=0x02000000;GP0=0;GP0=320|(240<<16);
    for(u32 i=0;i<8;i++){
        GP0=0x60000000|((progress&(1u<<i))?0xffffff:0x202020);
        GP0=(16+i*36)|(64<<16);GP0=24|(32<<16);
    }
}
#ifndef MRR_CARD_LIBRARY
void main(void){
    GP1=0;GP1=0x08000001;GP1=0x06c60260;GP1=0x07040010;GP1=0x05000000;
    GP0=0xe1000400;GP0=0xe3000000;GP0=0xe403bd3f;GP0=0xe5000000;GP0=0xe6000000;GP1=0x03000000;
    for(u32 i=0;i<16;i++)report[i]=0;
    if(readSector(65)){
        u8 checksum=0;for(u32 i=0;i<127;i++)checksum^=sector[i];
        if(sector[0]=='M'&&sector[1]=='2'&&sector[2]=='6'&&sector[3]==1&&checksum==sector[127])
            for(u32 i=0;i<4;i++)progress|=(u32)sector[4+i]<<(i*8);
    }else errors++;
    loaded=progress;
#if MRR_CARD_PORT
    report[9]=MRR_CARD_PORT;
#endif
    report[0]=0x4336324d;report[1]=1;
    for(u32 frame=1;;frame++){
        u32 p1=pad(0),p2=pad(1);
        if((p1&(1<<14))&&!(oldPad&(1<<14))){progress++;save();}oldPad=p1;
        draw();report[2]=frame;report[3]=progress;report[4]=loaded;
        report[5]=saves;report[6]=errors;report[7]=p1;report[8]=p2;
        R32(0x1f801070)=~1u;while(!(R32(0x1f801070)&1)){}
    }
}
#endif
