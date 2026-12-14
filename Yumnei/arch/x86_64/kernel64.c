#include <stdint.h>

static inline void serial_write(char value)
{
    __asm__ volatile ("outb %0, $0x3f8" : : "a"(value));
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
    serial_print("\nYumnei: entered x86-64 long mode.\n");
    if (multiboot_magic == 0x36d76289u) {
        serial_print("Yumnei: Multiboot2 handoff verified.\n");
    } else {
        serial_print("Yumnei: warning: unexpected Multiboot2 magic.\n");
    }
    serial_print("Yumnei: x86-64 bootstrap smoke test passed.\n");
    for (;;) __asm__ volatile ("cli; hlt");
}
