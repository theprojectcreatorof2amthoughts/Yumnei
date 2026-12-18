#include "../app.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

struct memory_file {
    char bytes[YN_EDFL_CAPACITY];
    size_t length;
};

struct fake_terminal {
    int keys[4];
    size_t next;
    size_t draws;
};

static int fake_read_key(void *context)
{
    struct fake_terminal *terminal = context;
    if (terminal->next >= 3u) return -1;
    return terminal->keys[terminal->next++];
}

static void fake_draw(void *context, const struct yn_edfl_buffer *buffer,
                      size_t line, size_t column, size_t first_visible,
                      const char *path, int modified, const char *status)
{
    struct fake_terminal *terminal = context;
    (void)buffer; (void)line; (void)column; (void)first_visible;
    (void)path; (void)modified; (void)status;
    ++terminal->draws;
}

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
    assert(b.cursor == 0);
    yn_edfl_home(&b);
    assert(b.cursor == 0);
    yn_edfl_end(&b);
    assert(b.cursor == 2);
    assert(yn_edfl_delete(&b) == 0);
    assert(b.length == 3 && memcmp(b.data, "abc", 3) == 0);
    assert(yn_edfl_backspace(&b) == 0);
    assert(b.length == 2 && memcmp(b.data, "ac", 2) == 0);

    assert(yn_edfl_save(&b, memory_write, &file, "note.txt") == 0);
    assert(!b.modified && file.length == b.length);
    yn_edfl_init(&b);
    assert(yn_edfl_open(&b, memory_read, &file, "note.txt") == 0);
    assert(b.length == 2 && memcmp(b.data, "ac", 2) == 0);
    assert(!b.modified);

    assert(yn_edfl_load(&b, "12345", YN_EDFL_CAPACITY + 1u) == -1);

    {
        struct fake_terminal fake = {{'z', YN_EDFL_KEY_SAVE, YN_EDFL_KEY_QUIT}, 0, 0};
        struct yn_edfl_terminal terminal = {&fake, fake_read_key, fake_draw};
        yn_edfl_init(&b);
        assert(yn_edfl_run(&b, "editor.txt", &terminal,
                           memory_write, &file) == 0);
        assert(file.length == 1 && file.bytes[0] == 'z');
        assert(fake.draws == 3);
    }

    puts("Yumnei EDFL editing-engine tests passed");
    return 0;
}
