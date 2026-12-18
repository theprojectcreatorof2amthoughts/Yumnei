#ifndef YUMNEI_EDFL_H
#define YUMNEI_EDFL_H

#include <stddef.h>

#define YN_EDFL_CAPACITY (64u * 1024u)

struct yn_edfl_buffer {
    char data[YN_EDFL_CAPACITY];
    size_t length;
    size_t cursor;
    int modified;
};

/* Storage-independent editing engine shared by i686 and x86-64 frontends. */
void yn_edfl_init(struct yn_edfl_buffer *buffer);
int yn_edfl_load(struct yn_edfl_buffer *buffer, const void *bytes, size_t length);
int yn_edfl_insert(struct yn_edfl_buffer *buffer, char value);
int yn_edfl_backspace(struct yn_edfl_buffer *buffer);
int yn_edfl_delete(struct yn_edfl_buffer *buffer);
void yn_edfl_left(struct yn_edfl_buffer *buffer);
void yn_edfl_right(struct yn_edfl_buffer *buffer);
void yn_edfl_home(struct yn_edfl_buffer *buffer);
void yn_edfl_end(struct yn_edfl_buffer *buffer);
void yn_edfl_up(struct yn_edfl_buffer *buffer);
void yn_edfl_down(struct yn_edfl_buffer *buffer);
size_t yn_edfl_line_column(const struct yn_edfl_buffer *buffer);
size_t yn_edfl_line_count(const struct yn_edfl_buffer *buffer);

/* Callbacks keep the editor independent of a particular VFS/syscall ABI. */
typedef int (*yn_edfl_read_fn)(void *context, const char *path,
                               void *destination, size_t capacity,
                               size_t *bytes_read);
typedef int (*yn_edfl_write_fn)(void *context, const char *path,
                                const void *source, size_t length);

int yn_edfl_open(struct yn_edfl_buffer *buffer, yn_edfl_read_fn read_file,
                 void *context, const char *path);
int yn_edfl_save(struct yn_edfl_buffer *buffer, yn_edfl_write_fn write_file,
                 void *context, const char *path);

#endif
