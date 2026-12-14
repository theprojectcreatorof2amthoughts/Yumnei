#include "../yex.h"

#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static void put16(uint8_t *p, uint16_t v) { p[0]=(uint8_t)v; p[1]=(uint8_t)(v>>8); }
static void put32(uint8_t *p, uint32_t v) { for (unsigned i=0;i<4;i++) p[i]=(uint8_t)(v>>(8*i)); }
static void put64(uint8_t *p, uint64_t v) { for (unsigned i=0;i<8;i++) p[i]=(uint8_t)(v>>(8*i)); }

int main(void)
{
    uint8_t file[84] = {0};
    struct yn_yex_image image;
    memcpy(file, "YEX1", 4);
    put16(file+4, 1); put16(file+6, 80); put16(file+8, 1);
    put64(file+16, sizeof(file));
    put64(file+24, 80); put64(file+32, 4);
    put64(file+40, 84); put64(file+48, 0);
    put64(file+56, 0); put32(file+64, 0); put32(file+68, 65536);
    file[80]=0xC3; /* ret */
    assert(yn_yex_validate(file, sizeof(file), &image) == 0);
    assert(image.code == file+80 && image.header->entry_offset == 0);
    assert(yn_yex_validate(file, sizeof(file)-1, &image) != 0);
    file[0]='E';
    assert(yn_yex_validate(file, sizeof(file), &image) != 0);
    file[0]='Y'; put64(file+32, UINT64_MAX);
    assert(yn_yex_validate(file, sizeof(file), &image) != 0);
    puts("Yumnei YEX header validation tests passed");
    return 0;
}
