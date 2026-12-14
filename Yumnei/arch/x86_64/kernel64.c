#include <stdint.h>

static inline void outb(uint16_t port, uint8_t value)
{
    __asm__ volatile ("outb %0, %1" : : "a"(value), "Nd"(port));
}

static void serial_init(void)
{
    outb(0x3f9, 0x00);
    outb(0x3fb, 0x80);
    outb(0x3f8, 0x03);
    outb(0x3f9, 0x00);
    outb(0x3fb, 0x03);
    outb(0x3fa, 0xc7);
    outb(0x3fc, 0x0b);
}

static void serial_write(char value)
{
    for (uint32_t timeout = 0; timeout < 1000000; ++timeout) {
        uint8_t status;
        __asm__ volatile ("inb %1, %0" : "=a"(status) : "Nd"((uint16_t)0x3fd));
        if (status & 0x20) break;
    }
    outb(0x3f8, (uint8_t)value);
}

static void serial_print(const char *text)
{
    while (*text) {
        if (*text == '\n') serial_write('\r');
        serial_write(*text++);
    }
}

void kernel64_main(uint32_t multiboot_magic, uint32_t multiboot_info)
{
    (void)multiboot_info;
    serial_init();
    serial_print("\nYumnei: entered x86-64 long mode.\n");
    if (multiboot_magic == 0x36d76289u) {
        serial_print("Yumnei: Multiboot2 handoff verified.\n");
    } else {
        serial_print("Yumnei: warning: unexpected Multiboot2 magic.\n");
    }
    serial_print("Yumnei: x86-64 bootstrap smoke test passed.\n");
    for (;;) __asm__ volatile ("cli; hlt");
}
