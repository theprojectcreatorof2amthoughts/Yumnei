#ifndef YUMNEI_ELF_FORMAT_H
#define YUMNEI_ELF_FORMAT_H

#include <stddef.h>
#include <stdint.h>

#define YN_ELF64_MAX_PHDRS 128u
#define YN_ELF64_PT_LOAD 1u
#define YN_ELF64_PT_DYNAMIC 2u
#define YN_ELF64_PT_INTERP 3u
#define YN_ELF64_PT_TLS 7u
#define YN_ELF64_PF_X 1u
#define YN_ELF64_PF_W 2u
#define YN_ELF64_PF_R 4u

struct yn_elf64_segment {
    uint64_t offset;
    uint64_t virtual_address;
    uint64_t file_size;
    uint64_t memory_size;
    uint64_t alignment;
    uint32_t flags;
};

struct yn_elf64_image {
    uint64_t entry;
    uint16_t type;
    uint16_t machine;
    uint16_t segment_count;
    struct yn_elf64_segment segments[YN_ELF64_MAX_PHDRS];
};

/*
 * Strictly parse the ELF64 load map. This routine does not execute the image
 * or claim dynamic-linker compatibility. It accepts ET_EXEC and ET_DYN
 * metadata, and reports PT_INTERP/PT_DYNAMIC/PT_TLS to the caller.
 */
int yn_elf64_parse(const void *bytes, size_t length,
                   struct yn_elf64_image *out,
                   int *has_interpreter, int *has_dynamic, int *has_tls);

#endif
