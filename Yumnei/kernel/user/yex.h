#ifndef YUMNEI_YEX_H
#define YUMNEI_YEX_H

#include <stddef.h>
#include <stdint.h>

#define YN_YEX_VERSION 1u
#define YN_YEX_ARCH_X86_64 1u
#define YN_YEX_HEADER_SIZE 80u
#define YN_YEX_MAX_BSS (16u * 1024u * 1024u)
#define YN_YEX_MIN_STACK (64u * 1024u)
#define YN_YEX_MAX_STACK (8u * 1024u * 1024u)

struct yn_yex_header {
    uint8_t magic[4];       /* "YEX1" */
    uint16_t version;
    uint16_t header_size;
    uint16_t architecture;
    uint16_t flags;         /* must be zero in v1 */
    uint64_t file_size;
    uint64_t code_offset;
    uint64_t code_size;
    uint64_t data_offset;
    uint64_t data_size;
    uint64_t entry_offset;  /* relative to code_offset */
    uint32_t bss_size;
    uint32_t stack_size;
    uint8_t reserved[12];
} __attribute__((packed));

struct yn_yex_image {
    const uint8_t *file;
    size_t file_size;
    const struct yn_yex_header *header;
    const uint8_t *code;
    const uint8_t *data;
};

int yn_yex_validate(const void *file, size_t file_size,
                    struct yn_yex_image *image);

#endif
