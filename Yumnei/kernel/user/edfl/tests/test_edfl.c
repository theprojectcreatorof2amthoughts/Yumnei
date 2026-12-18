#include "../edfl.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

struct memory_file {
    char bytes[YN_EDFL_CAPACITY];
    size_t length;
};

static int memory_read(void *context, const char *path, void *destination,
                       size_t capacity, size_t *bytes_read)
{
    struct memory_file *file = context;
    (void)path;
    if (file->length > capacity) return -1;
    memcpy(destination, file->bytes, file->length);
    *bytes_read = file->length;
    return 0;
}

static int memory_write(void *context, const char *path, const void *source,
                        size_t length)
{
    struct memory_file *file = context;
    (void)path;
    if (length > sizeof(file->bytes)) return -1;
    memcpy(file->bytes, source, length);
    file->length = length;
    return 0;
}

int main(void)
{
    struct yn_edfl_buffer b;
    struct memory_file file = {{0}, 0};

    yn_edfl_init(&b);
    assert(yn_edfl_line_count(&b) == 1);
    assert(yn_edfl_insert(&b, 'a') == 0);
    assert(yn_edfl_insert(&b, 'b') == 0);
    assert(yn_edfl_insert(&b, '\n') == 0);
    assert(yn_edfl_insert(&b, 'c') == 0);
    assert(b.length == 4 && b.cursor == 4 && b.modified);
    assert(yn_edfl_line_count(&b) == 2);

    yn_edfl_up(&b);
    assert(b.cursor == 1);
    yn_edfl_home(&b);
    assert(b.cursor == 0);
    yn_edfl_end(&b);
    assert(b.cursor == 2);
    assert(yn_edfl_delete(&b) == 0);
    assert(b.length == 3 && memcmp(b.data, "ab\nc", 3) == 0);
    assert(yn_edfl_backspace(&b) == 0);
    assert(b.length == 2 && memcmp(b.data, "a\nc", 2) == 0);

    assert(yn_edfl_save(&b, memory_write, &file, "note.txt") == 0);
    assert(!b.modified && file.length == b.length);
    yn_edfl_init(&b);
    assert(yn_edfl_open(&b, memory_read, &file, "note.txt") == 0);
    assert(b.length == 2 && memcmp(b.data, "a\nc", 2) == 0);
    assert(!b.modified);

    assert(yn_edfl_load(&b, "12345", YN_EDFL_CAPACITY + 1u) == -1);
    puts("Yumnei EDFL editing-engine tests passed");
    return 0;
}
