#include "yex.h"

#include <string.h>

static int range_valid(uint64_t offset, uint64_t length, size_t total)
{
    return offset <= total && length <= (uint64_t)total - offset;
}

int yn_yex_validate(const void *file, size_t file_size,
                    struct yn_yex_image *image)
{
    if (!file || !image || file_size < YN_YEX_HEADER_SIZE) return -1;
    const uint8_t *bytes = (const uint8_t *)file;
    const struct yn_yex_header *h = (const struct yn_yex_header *)file;
    if (memcmp(h->magic, "YEX1", 4) != 0 ||
        h->version != YN_YEX_VERSION ||
        h->header_size != YN_YEX_HEADER_SIZE ||
        h->architecture != YN_YEX_ARCH_X86_64 || h->flags != 0 ||
        h->file_size != file_size || h->code_size == 0 ||
        h->entry_offset >= h->code_size ||
        h->bss_size > YN_YEX_MAX_BSS ||
        h->stack_size < YN_YEX_MIN_STACK ||
        h->stack_size > YN_YEX_MAX_STACK ||
        !range_valid(h->code_offset, h->code_size, file_size) ||
        !range_valid(h->data_offset, h->data_size, file_size) ||
        h->code_offset < h->header_size ||
        h->code_offset > UINT64_MAX - h->code_size ||
        h->data_offset > UINT64_MAX - h->data_size ||
        h->data_offset < h->code_offset + h->code_size)
        return -1;
    for (size_t i = 0; i < sizeof(h->reserved); ++i)
        if (h->reserved[i] != 0) return -1;
    if (h->code_offset > UINT64_MAX - h->code_size ||
        h->data_offset > UINT64_MAX - h->data_size)
        return -1;

    image->file = bytes;
    image->file_size = file_size;
    image->header = h;
    image->code = bytes + h->code_offset;
    image->data = h->data_size ? bytes + h->data_offset : NULL;
    return 0;
}
