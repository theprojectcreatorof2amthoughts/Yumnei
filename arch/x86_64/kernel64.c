#include <stdint.h>

#define MULTIBOOT2_BOOT_MAGIC 0x36d76289u
#define MULTIBOOT2_INFO_LIMIT 0x40000000u
#define MULTIBOOT2_TAG_END 0u
#define MULTIBOOT2_TAG_MMAP 6u
#define MULTIBOOT2_MMAP_ENTRY_MIN_SIZE 24u

struct mb2_info_header {
    uint32_t total_size;
    uint32_t reserved;
};

struct mb2_tag {
    uint32_t type;
    uint32_t size;
};

struct mb2_mmap_tag {
    uint32_t type;
    uint32_t size;
    uint32_t entry_size;
    uint32_t entry_version;
};

struct mb2_mmap_entry {
    uint64_t address;
    uint64_t length;
    uint32_t type;
    uint32_t reserved;
};

static inline void outb(uint16_t port, uint8_t value)
{
    __asm__ volatile ("outb %0, %1" : : "a"(value), "Nd"(port));
}

static inline uint8_t inb(uint16_t port)
{
    uint8_t value;
    __asm__ volatile ("inb %1, %0" : "=a"(value) : "Nd"(port));
    return value;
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
        if (inb(0x3fd) & 0x20) break;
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

static void serial_hex64(uint64_t value)
{
    static const char digits[] = "0123456789ABCDEF";
    serial_print("0x");
    for (int shift = 60; shift >= 0; shift -= 4)
        serial_write(digits[(value >> shift) & 0x0f]);
}

static void serial_decimal(uint32_t value)
{
    char digits[11];
    uint32_t count = 0;
    if (value == 0) {
        serial_write('0');
        return;
    }
    while (value && count < sizeof(digits)) {
        digits[count++] = (char)('0' + value % 10);
        value /= 10;
    }
    while (count) serial_write(digits[--count]);
}

static const char *memory_type_name(uint32_t type)
{
    switch (type) {
    case 1: return "available";
    case 3: return "ACPI reclaimable";
    case 4: return "ACPI NVS";
    case 5: return "bad memory";
    default: return "reserved";
    }
}

/*
 * The bootstrap currently identity-maps the first GiB. Validate the complete
 * Multiboot2 information block against that mapping before dereferencing it.
 * Report physical ranges only; this routine does not access the ranges listed
 * by the firmware.
 */
static void inspect_memory_map(uint32_t info_address)
{
    if ((info_address & 7u) != 0 || info_address > MULTIBOOT2_INFO_LIMIT - 16u) {
        serial_print("Yumnei: invalid Multiboot2 information address.\n");
        return;
    }

    const volatile struct mb2_info_header *info =
        (const volatile struct mb2_info_header *)(uintptr_t)info_address;
    uint32_t total_size = info->total_size;

    if (total_size < 16u || total_size > MULTIBOOT2_INFO_LIMIT - info_address) {
        serial_print("Yumnei: invalid Multiboot2 information size.\n");
        return;
    }

    uint32_t offset = 8u;
    uint32_t map_count = 0;
    uint32_t available_count = 0;
    uint32_t end_seen = 0;

    serial_print("Yumnei: parsing Multiboot2 memory map...\n");

    while (offset <= total_size - 8u) {
        const volatile struct mb2_tag *tag =
            (const volatile struct mb2_tag *)(uintptr_t)(info_address + offset);
        uint32_t tag_size = tag->size;

        if (tag_size < 8u || tag_size > total_size - offset) {
            serial_print("Yumnei: malformed Multiboot2 tag.\n");
            return;
        }

        if (tag->type == MULTIBOOT2_TAG_END) {
            if (tag_size != 8u) {
                serial_print("Yumnei: malformed Multiboot2 end tag.\n");
                return;
            }
            end_seen = 1;
            break;
        }

        if (tag->type == MULTIBOOT2_TAG_MMAP) {
            const volatile struct mb2_mmap_tag *mmap =
                (const volatile struct mb2_mmap_tag *)tag;
            if (tag_size < 16u ||
                mmap->entry_size < MULTIBOOT2_MMAP_ENTRY_MIN_SIZE ||
                (tag_size - 16u) % mmap->entry_size != 0u) {
                serial_print("Yumnei: malformed Multiboot2 memory map.\n");
                return;
            }

            uint32_t entries = (tag_size - 16u) / mmap->entry_size;
            const volatile uint8_t *entry_bytes =
                (const volatile uint8_t *)mmap + 16u;

            for (uint32_t i = 0; i < entries; ++i) {
                const volatile struct mb2_mmap_entry *entry =
                    (const volatile struct mb2_mmap_entry *)(entry_bytes +
                        (uintptr_t)i * mmap->entry_size);
                serial_print("  [");
                serial_decimal(map_count);
                serial_print("] base=");
                serial_hex64(entry->address);
                serial_print(" length=");
                serial_hex64(entry->length);
                serial_print(" type=");
                serial_decimal(entry->type);
                serial_print(" (");
                serial_print(memory_type_name(entry->type));
                serial_print(")\n");
                ++map_count;
                if (entry->type == 1u) ++available_count;
            }
        }

        if (tag_size > UINT32_MAX - 7u) {
            serial_print("Yumnei: Multiboot2 tag alignment overflow.\n");
            return;
        }
        uint32_t aligned_size = (tag_size + 7u) & ~7u;
        if (aligned_size > total_size - offset) {
            serial_print("Yumnei: truncated Multiboot2 tag padding.\n");
            return;
        }
        offset += aligned_size;
    }

    if (!end_seen) {
        serial_print("Yumnei: missing Multiboot2 end tag.\n");
        return;
    }
    if (map_count == 0) {
        serial_print("Yumnei: no Multiboot2 memory map was provided.\n");
        return;
    }

    serial_print("Yumnei: memory map entries: ");
    serial_decimal(map_count);
    serial_print(", available regions: ");
    serial_decimal(available_count);
    serial_print(".\n");
}

void kernel64_main(uint32_t multiboot_magic, uint32_t multiboot_info)
{
    serial_init();
    serial_print("\nuser: root\n\n");
    serial_print("Yumnei V2.1\n");
    serial_print("Distributed by YNU Systems\n\n");
    serial_print("Yumnei: entered x86-64 long mode.\n");

    if (multiboot_magic != MULTIBOOT2_BOOT_MAGIC) {
        serial_print("Yumnei: fatal: invalid Multiboot2 handoff magic.\n");
        for (;;) __asm__ volatile ("cli; hlt");
    }

    serial_print("Yumnei: Multiboot2 handoff verified.\n");
    inspect_memory_map(multiboot_info);
    serial_print("Yumnei: x86-64 memory-map discovery milestone passed.\n");

    for (;;) __asm__ volatile ("cli; hlt");
}
