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
    memset(b, 0, 0x114);
    memcpy(b, "\177ELF", 4);
    b[4]=2; b[5]=1; b[6]=1;
    put16(b+16, 2); put16(b+18, 62); put32(b+20, 1);
    put64(b+24, 0x400100); put64(b+32, 64);
    put16(b+52, 64); put16(b+54, 56); put16(b+56, 1);
    put32(b+64, 1); put32(b+68, 5);
    put64(b+72, 0x100); put64(b+80, 0x400100);
    put64(b+96, 2); put64(b+104, 0x1000);
    b[0x100]=0x90; b[0x101]=0xc3;
}

int main(void)
{
    uint8_t bytes[0x114];
    struct yn_elf64_image image;
    int interp, dynamic, tls;
    make_elf(bytes);
    assert(yn_elf64_parse(bytes, sizeof(bytes), &image, &interp, &dynamic, &tls)==0);
    assert(image.type==2 && image.machine==62 && image.segment_count==1);
    assert(image.entry==0x400100 && image.segments[0].file_size==2);
    assert(!interp && !dynamic && !tls);

    /* Add PT_INTERP alongside the PT_LOAD; the parser reports the runtime
       requirement rather than treating the image as a flat native blob. */
    put16(bytes+56, 2);
    put32(bytes+120, 3);
    put64(bytes+128, 0x110);
    put64(bytes+152, 4);
    memcpy(bytes+0x110, "/ld", 4);
    assert(yn_elf64_parse(bytes, sizeof(bytes), &image, &interp, &dynamic, &tls)==0);
    assert(interp==1 && image.segment_count==1);

    bytes[4]=1;
    assert(yn_elf64_parse(bytes, sizeof(bytes), &image, &interp, &dynamic, &tls)!=0);

    /* Writable+executable load segments are rejected. */
    make_elf(bytes);
    put32(bytes+68, 7);
    assert(yn_elf64_parse(bytes, sizeof(bytes), &image, &interp, &dynamic, &tls)!=0);

    /* Reject a segment whose virtual range wraps around the address space. */
    make_elf(bytes);
    put64(bytes+80, UINT64_MAX-1u);
    put64(bytes+104, 0);
    assert(yn_elf64_parse(bytes, sizeof(bytes), &image, &interp, &dynamic, &tls)!=0);

    /* An interpreter path must be unique and bounded. */
    make_elf(bytes);
    put16(bytes+56, 3);
    put32(bytes+120, 3);
    put64(bytes+128, 0x110);
    put64(bytes+152, 4);
    memcpy(bytes+0x110, "/ld", 4);
    put32(bytes+176, 3);
    put64(bytes+184, 0x110);
    put64(bytes+208, 4);
    assert(yn_elf64_parse(bytes, sizeof(bytes), &image, &interp, &dynamic, &tls)!=0);

    puts("ELF64 program-header parser tests passed");
    return 0;
}
