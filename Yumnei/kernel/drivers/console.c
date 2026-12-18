#include "kernel/types.h"
#include "kernel/arch/io.h"
#include "kernel/drivers/console.h"
#define VGA_TEXT_BUFFER ((volatile uint16_t *)0xB8000)
#define VGA_WIDTH 80u
#define VGA_HEIGHT 25u
#define VGA_CELLS (VGA_WIDTH * VGA_HEIGHT)
#define VGA_COLOR 0x0Au
#define TAB_WIDTH 4u
#define COM1 0x3F8u

static void serial_init(void) {
    outb(COM1+1u,0); outb(COM1+3u,0x80u); outb(COM1,3u);
    outb(COM1+1u,0); outb(COM1+3u,3u); outb(COM1+2u,0xC7u); outb(COM1+4u,0x0Bu);
}
static void serial_putc(char c) {
    for(uint32_t i=0;i<10000u;i++) {
        if(inb(COM1+5u)&0x20u) { outb(COM1,(uint8_t)c); return; }
    }
}
static uint16_t cursor_pos;
static void update_cursor(void) {
    outb(0x3D4,0x0F); outb(0x3D5,(uint8_t)(cursor_pos&0xFFu));
    outb(0x3D4,0x0E); outb(0x3D5,(uint8_t)((cursor_pos>>8)&0xFFu));
}
static void scroll_up(void) {
    for(uint32_t i=0;i<VGA_WIDTH*(VGA_HEIGHT-1u);++i) VGA_TEXT_BUFFER[i]=VGA_TEXT_BUFFER[i+VGA_WIDTH];
    for(uint32_t i=VGA_WIDTH*(VGA_HEIGHT-1u);i<VGA_CELLS;++i) VGA_TEXT_BUFFER[i]=(uint16_t)' '|((uint16_t)VGA_COLOR<<8);
    cursor_pos=(uint16_t)(cursor_pos-VGA_WIDTH);
}
void console_clear(void) {
    for(uint32_t i=0;i<VGA_CELLS;++i) VGA_TEXT_BUFFER[i]=(uint16_t)' '|((uint16_t)VGA_COLOR<<8);
    cursor_pos=0; update_cursor();
}
static void console_putc(char c) {
    if(c=='\n') serial_putc('\r');
    serial_putc(c);
    if(c=='\n') cursor_pos=(uint16_t)(cursor_pos+VGA_WIDTH-(cursor_pos%VGA_WIDTH));
    else if(c=='\r') cursor_pos=(uint16_t)(cursor_pos-(cursor_pos%VGA_WIDTH));
    else if(c=='\b') {
        if(cursor_pos>0) { --cursor_pos; VGA_TEXT_BUFFER[cursor_pos]=(uint16_t)' '|((uint16_t)VGA_COLOR<<8); }
    } else if(c=='\t') {
        do { console_putc(' '); } while(cursor_pos%TAB_WIDTH!=0);
        return;
    } else VGA_TEXT_BUFFER[cursor_pos++]=(uint16_t)(uint8_t)c|((uint16_t)VGA_COLOR<<8);
    while(cursor_pos>=VGA_CELLS) scroll_up();
    update_cursor();
}
void console_init(void) { serial_init(); console_clear(); }
void console_write_char(char c) { console_putc(c); }
void console_write(const char *s) { while(s&&*s) console_putc(*s++); }
