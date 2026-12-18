#include "elf_format.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static void put16(uint8_t *p, uint16_t v) { p[0]=(uint8_t)v; p[1]=(uint8_t)(v>>8); }
static void put32(uint8_t *p, uint32_t v) { for (unsigned i=0;i<4;i++) p[i]=(uint8_t)(v>>(i*8)); }
static void put64(uint8_t *p, uint64_t v) { for (unsigned i=0;i<8;i++) p[i]=(uint8_t)(v>>(i*8)); }

static void make_elf(uint8_t *b)
{
    memset(b, 0, 0x102);
    memcpy(b, "\177ELF", 4);
    b[4]=2; b[5]=1; b[6]=1;
    put16(b+16, 2); put16(b+18, 62); put32(b+20, 1);
    put64(b+24, 0x400100); put64(b+32, 64);
    put16(b+52, 64); put16(b+54, 56); put16(b+56, 1);
    put32(b+64, 1); put32(b+68, 5);
    put64(b+72, 0x100); put64(b+80, 0x400000);
    put64(b+96, 2); put64(b+104, 0x1000);
    b[0x100]=0x90; b[0x101]=0xc3;
}

int main(void)
{
    uint8_t bytes[0x102];
    struct yn_elf64_image image;
    int interp, dynamic, tls;
    make_elf(bytes);
    assert(yn_elf64_parse(bytes, sizeof(bytes), &image, &interp, &dynamic, &tls)==0);
    assert(image.type==2 && image.machine==62 && image.segment_count==1);
    assert(image.entry==0x400100 && image.segments[0].file_size==2);
    assert(!interp && !dynamic && !tls);

    /* Dynamic/interpreter metadata is reported rather than misclassified
       as a flat YEX-native image. */
    put32(bytes+64, 3);
    put64(bytes+72, 0x100); put64(bytes+96, 2);
    bytes[0x101]=0;
    assert(yn_elf64_parse(bytes, sizeof(bytes), &image, &interp, &dynamic, &tls)==0);
    assert(interp==1);

    bytes[4]=1;
    assert(yn_elf64_parse(bytes, sizeof(bytes), &image, &interp, &dynamic, &tls)!=0);
    puts("ELF64 program-header parser tests passed");
    return 0;
}
