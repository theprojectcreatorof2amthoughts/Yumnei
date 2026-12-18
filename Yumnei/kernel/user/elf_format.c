#include "elf_format.h"

#include <string.h>

#define ELF_HEADER_SIZE 64u
#define ELF_PHDR_SIZE 56u
#define ELFCLASS64 2u
#define ELFDATA2LSB 1u
#define EV_CURRENT 1u
#define ET_EXEC 2u
#define ET_DYN 3u
#define EM_X86_64 62u
#define ELF_PF_MASK 7u
#define ELF_INTERP_MAX 4096u

struct elf64_ehdr {
    unsigned char ident[16];
    uint16_t type, machine;
    uint32_t version;
    uint64_t entry, phoff, shoff;
    uint32_t flags;
    uint16_t ehsize, phentsize, phnum, shentsize, shnum, shstrndx;
} __attribute__((packed));

struct elf64_phdr {
    uint32_t type, flags;
    uint64_t offset, vaddr, paddr, filesz, memsz, align;
} __attribute__((packed));

static int range_ok(uint64_t offset, uint64_t size, size_t length)
{
    return offset <= (uint64_t)length &&
           size <= (uint64_t)length - offset;
}

static int power_of_two_or_zero(uint64_t value)
{
    return value == 0 || (value & (value - 1u)) == 0;
}

int yn_elf64_parse(const void *bytes, size_t length,
                   struct yn_elf64_image *out,
                   int *has_interpreter, int *has_dynamic, int *has_tls)
{
    if (!bytes || !out || !has_interpreter || !has_dynamic || !has_tls ||
        length < ELF_HEADER_SIZE)
        return -1;

    const unsigned char *raw = (const unsigned char *)bytes;
    const struct elf64_ehdr *eh = (const struct elf64_ehdr *)bytes;
    if (raw[0] != 0x7f || raw[1] != 'E' || raw[2] != 'L' || raw[3] != 'F' ||
        eh->ident[4] != ELFCLASS64 || eh->ident[5] != ELFDATA2LSB ||
        eh->ident[6] != EV_CURRENT || eh->version != EV_CURRENT ||
        eh->machine != EM_X86_64 ||
        (eh->type != ET_EXEC && eh->type != ET_DYN) ||
        eh->ehsize != ELF_HEADER_SIZE || eh->phentsize != ELF_PHDR_SIZE ||
        eh->phnum == 0 || eh->phnum > YN_ELF64_MAX_PHDRS ||
        !range_ok(eh->phoff, (uint64_t)eh->phnum * ELF_PHDR_SIZE, length))
        return -1;

    memset(out, 0, sizeof(*out));
    *has_interpreter = 0;
    *has_dynamic = 0;
    *has_tls = 0;
    out->entry = eh->entry;
    out->type = eh->type;
    out->machine = eh->machine;

    const struct elf64_phdr *ph =
        (const struct elf64_phdr *)(raw + eh->phoff);
    uint64_t lowest = UINT64_MAX;
    uint64_t highest = 0;
    int entry_executable = 0;

    for (uint16_t i = 0; i < eh->phnum; ++i) {
        const struct elf64_phdr *p =
            (const struct elf64_phdr *)((const unsigned char *)ph +
                                         (size_t)i * ELF_PHDR_SIZE);
        if (p->type == YN_ELF64_PT_INTERP) {
            if (*has_interpreter || !p->filesz ||
                p->filesz > ELF_INTERP_MAX ||
                !range_ok(p->offset, p->filesz, length) ||
                raw[p->offset + p->filesz - 1u] != 0)
                return -1;
            *has_interpreter = 1;
            continue;
        }
        if (p->type == YN_ELF64_PT_DYNAMIC) {
            *has_dynamic = 1;
            continue;
        }
        if (p->type == YN_ELF64_PT_TLS) {
            *has_tls = 1;
            continue;
        }
        if (p->type != YN_ELF64_PT_LOAD)
            continue;

        if (p->memsz < p->filesz ||
            !range_ok(p->offset, p->filesz, length) ||
            p->vaddr > UINT64_MAX - p->memsz ||
            !power_of_two_or_zero(p->align) ||
            (p->align > 1u && (p->vaddr % p->align) != (p->offset % p->align)) ||
            (p->flags & ~ELF_PF_MASK) != 0 ||
            ((p->flags & (YN_ELF64_PF_W | YN_ELF64_PF_X)) ==
             (YN_ELF64_PF_W | YN_ELF64_PF_X)))
            return -1;
        if (!p->memsz)
            continue;
        if (out->segment_count >= YN_ELF64_MAX_PHDRS)
            return -1;

        uint64_t end = p->vaddr + p->memsz;
        if (p->vaddr < lowest) lowest = p->vaddr;
        if (end > highest) highest = end;
        if ((p->flags & YN_ELF64_PF_X) &&
            eh->entry >= p->vaddr && eh->entry < end)
            entry_executable = 1;

        struct yn_elf64_segment *s = &out->segments[out->segment_count++];
        s->offset = p->offset;
        s->virtual_address = p->vaddr;
        s->file_size = p->filesz;
        s->memory_size = p->memsz;
        s->alignment = p->align;
        s->flags = p->flags;
    }

    if (!out->segment_count || lowest == UINT64_MAX || highest <= lowest ||
        !entry_executable)
        return -1;

    /* Byte-overlapping PT_LOAD ranges are ambiguous to this loader. Page
       sharing is permitted and must be handled by the eventual page mapper. */
    for (uint16_t i = 0; i < out->segment_count; ++i) {
        const struct yn_elf64_segment *a = &out->segments[i];
        uint64_t a_end = a->virtual_address + a->memory_size;
        for (uint16_t j = (uint16_t)(i + 1u); j < out->segment_count; ++j) {
            const struct yn_elf64_segment *b = &out->segments[j];
            uint64_t b_end = b->virtual_address + b->memory_size;
            if (a->virtual_address < b_end && b->virtual_address < a_end)
                return -1;
        }
    }
    return 0;
}
