#include "ata64.h"

#define ATA_DATA 0x1F0u
#define ATA_COUNT 0x1F2u
#define ATA_LBA0 0x1F3u
#define ATA_LBA1 0x1F4u
#define ATA_LBA2 0x1F5u
#define ATA_DRIVE 0x1F6u
#define ATA_STATUS 0x1F7u
#define ATA_COMMAND 0x1F7u
#define ATA_CONTROL 0x3F6u
#define ST_ERR 0x01u
#define ST_DRQ 0x08u
#define ST_DF 0x20u
#define ST_BSY 0x80u
#define TIMEOUT 1000000u

static uint32_t sectors;

static inline void outb(uint16_t p,uint8_t v){__asm__ volatile("outb %0,%1"::"a"(v),"Nd"(p));}
static inline uint8_t inb(uint16_t p){uint8_t v;__asm__ volatile("inb %1,%0":"=a"(v):"Nd"(p));return v;}
static inline uint16_t inw(uint16_t p){uint16_t v;__asm__ volatile("inw %1,%0":"=a"(v):"Nd"(p));return v;}
static inline void outw(uint16_t p,uint16_t v){__asm__ volatile("outw %0,%1"::"a"(v),"Nd"(p));}

static void delay400(void){(void)inb(ATA_CONTROL);(void)inb(ATA_CONTROL);(void)inb(ATA_CONTROL);(void)inb(ATA_CONTROL);}
static int wait_not_busy(void){
    for(uint32_t i=0;i<TIMEOUT;i++){uint8_t s=inb(ATA_STATUS);if(!s||s==0xff)return -1;if(!(s&ST_BSY))return 0;__asm__ volatile("pause");}return -1;
}
static int wait_drq(void){
    for(uint32_t i=0;i<TIMEOUT;i++){uint8_t s=inb(ATA_STATUS);if(!s||s==0xff||(s&(ST_ERR|ST_DF)))return -1;if(!(s&ST_BSY)&&(s&ST_DRQ))return 0;__asm__ volatile("pause");}return -1;
}
static int wait_done(void){
    for(uint32_t i=0;i<TIMEOUT;i++){uint8_t s=inb(ATA_STATUS);if(!s||s==0xff||(s&(ST_ERR|ST_DF)))return -1;if(!(s&(ST_BSY|ST_DRQ)))return 0;__asm__ volatile("pause");}return -1;
}

int yn_ata64_init(void){
    sectors=0;
    outb(ATA_DRIVE,0xa0);delay400();
    outb(ATA_COUNT,0);outb(ATA_LBA0,0);outb(ATA_LBA1,0);outb(ATA_LBA2,0);
    outb(ATA_COMMAND,0xec);
    if(wait_not_busy()!=0||inb(ATA_LBA1)!=0||inb(ATA_LBA2)!=0||wait_drq()!=0)return -1;
    uint16_t identify[256];for(unsigned i=0;i<256;i++)identify[i]=inw(ATA_DATA);
    sectors=(uint32_t)identify[60]|((uint32_t)identify[61]<<16);
    return sectors?0:-1;
}
uint32_t yn_ata64_sector_count(void){return sectors;}

static int select_lba(uint32_t lba,uint8_t count,uint8_t command){
    if(!count||!sectors||lba>=sectors||count>sectors-lba||lba>0x0fffffffu||count>255)return -1;
    if(wait_not_busy()!=0)return -1;
    outb(ATA_DRIVE,(uint8_t)(0xe0u|((lba>>24)&0x0fu)));delay400();
    outb(ATA_COUNT,count);outb(ATA_LBA0,(uint8_t)lba);
    outb(ATA_LBA1,(uint8_t)(lba>>8));outb(ATA_LBA2,(uint8_t)(lba>>16));
    outb(ATA_COMMAND,command);return 0;
}
int yn_ata64_read(uint32_t lba,uint32_t count,void *buffer){
    if(!buffer||!count)return -1;
    uint16_t *out=(uint16_t*)buffer;
    while(count){uint8_t batch=(uint8_t)(count>255?255:count);if(select_lba(lba,batch,0x20)!=0)return -1;
        for(uint32_t s=0;s<batch;s++){if(wait_drq()!=0)return -1;for(unsigned w=0;w<256;w++)*out++=inw(ATA_DATA);}
        if(wait_done()!=0)return -1;lba+=batch;count-=batch;
    }return 0;
}
int yn_ata64_write(uint32_t lba,uint32_t count,const void *buffer){
    if(!buffer||!count)return -1;
    const uint16_t *in=(const uint16_t*)buffer;
    while(count){uint8_t batch=(uint8_t)(count>255?255:count);if(select_lba(lba,batch,0x30)!=0)return -1;
        for(uint32_t s=0;s<batch;s++){if(wait_drq()!=0)return -1;for(unsigned w=0;w<256;w++)outw(ATA_DATA,*in++);}
        outb(ATA_COMMAND,0xe7);if(wait_done()!=0)return -1;lba+=batch;count-=batch;
    }return 0;
}
