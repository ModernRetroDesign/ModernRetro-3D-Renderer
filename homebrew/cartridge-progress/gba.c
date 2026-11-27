/* SPDX-License-Identifier: MIT */
/* Original cartridge progress: A writes SRAM or ordinary Flash commands.
 * Native peripherals, CPU timing and Flash completion remain upstream-owned. */
#include <stdint.h>
#ifndef MRR_FLASH_BYTES
#define MRR_FLASH_BYTES 0
#endif
#if MRR_FLASH_BYTES == 131072
__attribute__((used)) const char save_signature[]="FLASH1M_V103";
#elif MRR_FLASH_BYTES == 65536
__attribute__((used)) const char save_signature[]="FLASH512_V130";
#else
__attribute__((used)) const char save_signature[]="SRAM_V113";
#endif
__attribute__((section(".telemetry"))) volatile uint8_t State[8];
#define REG16(a) (*(volatile uint16_t*)(a))
#define SAVE ((volatile uint8_t*)0x0e000000)
static void command(uint8_t value){SAVE[0x5555]=0xaa;SAVE[0x2aaa]=0x55;SAVE[0x5555]=value;}
static int write_progress(uint8_t count){
    const uint8_t bytes[3]={'M',26,count};
#if MRR_FLASH_BYTES
    command(0x80);SAVE[0x5555]=0xaa;SAVE[0x2aaa]=0x55;SAVE[0]=0x30;
    unsigned remaining=100000;while(SAVE[0]!=0xff&&--remaining){}if(!remaining)return 0;
#endif
    for(unsigned at=0;at<3;++at){
#if MRR_FLASH_BYTES
        command(0xa0);
#endif
        SAVE[at]=bytes[at];
        unsigned remaining=100000;while(SAVE[at]!=bytes[at]&&--remaining){}if(!remaining)return 0;
    }
    return 1;
}
void progress_main(void){
    REG16(0x04000208)=0;
    REG16(0x04000000)=0x0403;
    for(unsigned i=0;i<8;++i)State[i]=0;
    const unsigned loaded=SAVE[0]=='M'&&SAVE[1]==26&&SAVE[2]<32?SAVE[2]:0;
    State[5]=State[6]=(uint8_t)loaded;
    State[1]='2';State[2]='6';State[3]='P';State[4]=1;State[0]='M';
    unsigned previous=0;
    for(;;){
        while(REG16(0x04000006)>=160){}
        while(REG16(0x04000006)<160){}
        const unsigned key=(~REG16(0x04000130))&1;
        if(key&&!previous){
            ++State[6];
            if(write_progress(State[6]))++State[7];
        }
        previous=key;
        const uint16_t color=State[6]==3?0x7fff:0;
        volatile uint16_t*video=(volatile uint16_t*)0x06000000;
        for(unsigned i=0;i<240*160;++i)video[i]=color;
    }
}
