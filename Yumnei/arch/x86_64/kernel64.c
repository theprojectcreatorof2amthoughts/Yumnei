#include <stdint.h>
#include <stddef.h>

#define MB2_BOOT_MAGIC 0x36d76289u
#define MB2_TAG_END 0u
#define MB2_TAG_MMAP 6u
#define MB2_MAX_INFO_SIZE (1024u * 1024u)
#define BOOTSTRAP_IDENTITY_LIMIT (1ull << 30)

struct mb2_info_header { uint32_t total_size; uint32_t reserved; };
struct mb2_tag { uint32_t type; uint32_t size; };
struct mb2_mmap_tag {
    uint32_t type;
    uint32_t size;
    uint32_t entry_size;
    uint32_t entry_version;
};
struct mb2_mmap_entry {
    uint64_t base;
    uint64_t length;
    uint32_t type;
    uint32_t reserved;
} __attribute__((packed));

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
    outb(0x3f9, 0x00); outb(0x3fb, 0x80); outb(0x3f8, 0x03);
    outb(0x3f9, 0x00); outb(0x3fb, 0x03); outb(0x3fa, 0xc7);
    outb(0x3fc, 0x0b);
}
static void serial_write(char value)
{
    for (uint32_t timeout = 0; timeout < 1000000; ++timeout)
        if (inb(0x3fd) & 0x20u) break;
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
    for (int shift = 60; shift >= 0; shift -= 4)
        serial_write(digits[(value >> shift) & 0x0fu]);
}
static void serial_u32(uint32_t value)
{
    char digits[10];
    uint32_t count = 0;
    if (!value) { serial_write('0'); return; }
    while (value && count < sizeof(digits)) {
        digits[count++] = (char)('0' + value % 10u);
        value /= 10u;
    }
    while (count) serial_write(digits[--count]);
}
static const char *memory_type_name(uint32_t type)
{
    switch (type) {
    case 1: return "available";
    case 2: return "reserved";
    case 3: return "ACPI-reclaimable";
    case 4: return "ACPI-NVS";
    case 5: return "bad";
    default: return "unknown";
    }
}

/* The bootstrap currently maps only the first GiB. Never dereference boot data outside it. */
static int parse_multiboot2_memory_map(uint32_t physical_address)
{
    if (!physical_address || (physical_address & 7u) ||
        (uint64_t)physical_address + sizeof(struct mb2_info_header) > BOOTSTRAP_IDENTITY_LIMIT) {
        serial_print("Yumnei: invalid Multiboot2 information address.\n");
        return -1;
    }

    const struct mb2_info_header *info =
        (const struct mb2_info_header *)(uintptr_t)physical_address;
    uint32_t total_size = info->total_size;
    if (total_size < 16u || total_size > MB2_MAX_INFO_SIZE ||
        (uint64_t)physical_address + total_size > BOOTSTRAP_IDENTITY_LIMIT) {
        serial_print("Yumnei: invalid Multiboot2 information size.\n");
        return -1;
    }

    const uint8_t *bytes = (const uint8_t *)(uintptr_t)physical_address;
    uint32_t offset = 8u, usable_regions = 0, all_regions = 0;
    int found_map = 0, found_end = 0;

    while (offset <= total_size - 8u) {
        const struct mb2_tag *tag = (const struct mb2_tag *)(bytes + offset);
        if (tag->size < 8u || tag->size > total_size - offset) {
            serial_print("Yumnei: malformed Multiboot2 tag bounds.\n");
            return -1;
        }
        if (tag->type == MB2_TAG_END) {
            if (tag->size != 8u) {
                serial_print("Yumnei: malformed Multiboot2 end tag.\n");
                return -1;
            }
            found_end = 1;
            break;
        }
        if (tag->type == MB2_TAG_MMAP) {
            const struct mb2_mmap_tag *map = (const struct mb2_mmap_tag *)tag;
            if (map->size < 16u || map->entry_size < sizeof(struct mb2_mmap_entry) ||
                (map->size - 16u) % map->entry_size) {
                serial_print("Yumnei: malformed Multiboot2 memory map.\n");
                return -1;
            }
            found_map = 1;
            serial_print("Yumnei: Multiboot2 memory map (entry version ");
            serial_u32(map->entry_version);
            serial_print("):\n");

            uint32_t entries = (map->size - 16u) / map->entry_size;
            const uint8_t *entry_bytes = bytes + offset + 16u;
            for (uint32_t i = 0; i < entries; ++i) {
                const struct mb2_mmap_entry *entry =
                    (const struct mb2_mmap_entry *)(entry_bytes + (size_t)i * map->entry_size);
                serial_print("  base=0x"); serial_hex64(entry->base);
                serial_print(" length=0x"); serial_hex64(entry->length);
                serial_print(" type="); serial_u32(entry->type);
                serial_print(" ("); serial_print(memory_type_name(entry->type));
                serial_print(")\n");
                ++all_regions;
                if (entry->type == 1u) ++usable_regions;
            }
        }
        uint32_t aligned_size = (tag->size + 7u) & ~7u;
        if (aligned_size < tag->size || aligned_size > total_size - offset) {
            serial_print("Yumnei: Multiboot2 tag alignment overflow.\n");
            return -1;
        }
        offset += aligned_size;
    }
    if (!found_end || !found_map) {
        serial_print("Yumnei: required Multiboot2 end or memory-map tag missing.\n");
        return -1;
    }
    serial_print("Yumnei: memory map validated; regions=");
    serial_u32(all_regions);
    serial_print(", usable="); serial_u32(usable_regions);
    serial_print(".\n");
    return 0;
}

void kernel64_main(uint32_t multiboot_magic, uint32_t multiboot_info)
{
    serial_init();
    serial_print("\nYumnei V2.1\nDistributed by YNU Systems\n");
    serial_print("Yumnei: entered x86-64 long mode.\n");
    if (multiboot_magic != MB2_BOOT_MAGIC) {
        serial_print("Yumnei: fatal: invalid Multiboot2 boot magic.\n");
        for (;;) __asm__ volatile ("cli; hlt");
    }
    serial_print("Yumnei: Multiboot2 handoff verified.\n");
    if (parse_multiboot2_memory_map(multiboot_info) != 0) {
        serial_print("Yumnei: stopping because boot memory data is unsafe.\n");
        for (;;) __asm__ volatile ("cli; hlt");
    }
    serial_print("Yumnei: x86-64 boot and memory-map discovery passed.\n");
    for (;;) __asm__ volatile ("cli; hlt");
}
