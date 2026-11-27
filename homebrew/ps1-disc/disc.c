/* SPDX-License-Identifier: MIT
 * Original BIOS-booted disc/card fixture. CPU code uses normal CD-ROM commands,
 * SIO card files, controller packets and GP0 primitives. No emulator hooks.
 */
#define MRR_CARD_LIBRARY
#include "../ps1-progress/progress.c"
static u32 discNumber,discReads,discErrors;
static u8 discBytes[2048];
static u32 cdWait(void){
    for(u32 guard=0;guard<8000000;guard++){
        R8(0x1f801800)=1;u32 irq=R8(0x1f801803)&7;
        if(irq){report[14]=irq;R8(0x1f801800)=0;
            while(R8(0x1f801800)&0x20)report[15]=R8(0x1f801801);
            R8(0x1f801800)=1;R8(0x1f801803)=0x1f;R8(0x1f801800)=0;
            return irq;}
    }report[14]=0xff;return 0;
}
static void cdClear(void){
    R8(0x1f801800)=0;R8(0x1f801803)=0;
    for(u32 i=0;i<16;i++){
        R8(0x1f801800)=0;while(R8(0x1f801800)&0x20)(void)R8(0x1f801801);
        R8(0x1f801800)=1;R8(0x1f801803)=0x5f;
    }R8(0x1f801800)=0;
}
static u32 cdCommand(u32 command,const u8*parameters,u32 count){
    R8(0x1f801800)=0;
    u32 guard=0;while((R8(0x1f801800)&0x80)&&guard++<8000000){}
    if(guard>=8000000)return 0;
    for(u32 i=0;i<count;i++)R8(0x1f801802)=parameters[i];
    report[13]=command;R8(0x1f801801)=command;
    for(u32 i=0;i<8;i++){u32 irq=cdWait();if(irq==3)return 1;if(!irq||irq==5)return 0;}return 0;
}
static u32 cdComplete(void){for(u32 i=0;i<8;i++){u32 irq=cdWait();if(irq==2)return 1;if(!irq||irq==5)return 0;}return 0;}
static void readDiscMarker(void){
    cdClear();
    if(!cdCommand(0x0a,0,0)||!cdComplete()){discErrors++;return;}
    // LBA 200 plus the normal 150-sector address offset is 00:04:50 (BCD).
    const u8 location[3]={0,0x04,0x50};
    if(!cdCommand(0x02,location,3)||!cdCommand(0x06,0,0)){discErrors++;return;}
    u32 ready=0;for(u32 i=0;i<8;i++){u32 irq=cdWait();if(irq==1){ready=1;break;}if(!irq||irq==5)break;}
    if(!ready){discErrors++;return;}
    R8(0x1f801800)=0;R8(0x1f801803)=0x80;
    u32 guard=0;while(!(R8(0x1f801800)&0x40)&&guard++<8000000){}
    if(guard>=8000000){discErrors++;return;}
    for(u32 i=0;i<2048;i++)discBytes[i]=R8(0x1f801802);
    R8(0x1f801803)=0;
    if(!cdCommand(0x09,0,0)||!cdComplete()){discErrors++;return;}
    const u32 magic=(u32)discBytes[0]|(u32)discBytes[1]<<8|(u32)discBytes[2]<<16|(u32)discBytes[3]<<24;
    const u32 id=(u32)discBytes[4]|(u32)discBytes[5]<<8|(u32)discBytes[6]<<16|(u32)discBytes[7]<<24;
    const u32 check=(u32)discBytes[8]|(u32)discBytes[9]<<8|(u32)discBytes[10]<<16|(u32)discBytes[11]<<24;
    if(magic!=0x4436324d||id<1||id>2||check!=(id^0x26f00d55)){discErrors++;return;}
    discNumber=id;discReads++;
}
void main(void){
    GP1=0;GP1=0x08000001;GP1=0x06c60260;GP1=0x07040010;GP1=0x05000000;
    GP0=0xe1000400;GP0=0xe3000000;GP0=0xe403bd3f;GP0=0xe5000000;GP0=0xe6000000;GP1=0x03000000;
    for(u32 i=0;i<16;i++)report[i]=0;
    if(readSector(65)){
        u8 checksum=0;for(u32 i=0;i<127;i++)checksum^=sector[i];
        if(sector[0]=='M'&&sector[1]=='2'&&sector[2]=='6'&&sector[3]==1&&checksum==sector[127])
            for(u32 i=0;i<4;i++)progress|=(u32)sector[4+i]<<(i*8);
    }else errors++;
    loaded=progress;report[0]=0x4436324d;report[1]=1;
    for(u32 frame=1;;frame++){
        const u32 p1=pad(0),p2=pad(1);
        if((p1&(1<<14))&&!(oldPad&(1<<14))){progress++;save();}
        if((p1&(1<<3))&&!(oldPad&(1<<3)))readDiscMarker();oldPad=p1;
        draw();for(u32 i=0;i<2;i++){
            GP0=0x60000000|((discNumber&(1u<<i))?0x00ff00:0x202020);
            GP0=(16+i*36)|(128<<16);GP0=24|(32<<16);
        }
        report[2]=frame;report[3]=progress;report[4]=loaded;report[5]=saves;report[6]=errors;
        report[7]=p1;report[8]=p2;report[10]=discNumber;report[11]=discReads;report[12]=discErrors;
        R32(0x1f801070)=~1u;while(!(R32(0x1f801070)&1)){}
    }
}
