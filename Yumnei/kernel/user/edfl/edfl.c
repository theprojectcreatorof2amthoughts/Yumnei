#include "edfl.h"

#include <string.h>

static size_t line_start(const struct yn_edfl_buffer *b, size_t position)
{
    while (position && b->data[position - 1u] != '\n')
        --position;
    return position;
}

static size_t line_end(const struct yn_edfl_buffer *b, size_t position)
{
    while (position < b->length && b->data[position] != '\n')
        ++position;
    return position;
}

static size_t column_at(const struct yn_edfl_buffer *b, size_t position)
{
    return position - line_start(b, position);
}

static size_t position_for_column(const struct yn_edfl_buffer *b,
                                  size_t start, size_t column)
{
    size_t end = line_end(b, start);
    size_t available = end - start;
    return start + (column < available ? column : available);
}

void yn_edfl_init(struct yn_edfl_buffer *b)
{
    if (!b) return;
    b->length = 0;
    b->cursor = 0;
    b->modified = 0;
    b->data[0] = '\0';
}

int yn_edfl_load(struct yn_edfl_buffer *b, const void *bytes, size_t length)
{
    if (!b || (!bytes && length) || length > YN_EDFL_CAPACITY)
        return -1;
    if (length) memcpy(b->data, bytes, length);
    b->length = length;
    b->cursor = 0;
    b->modified = 0;
    if (length < YN_EDFL_CAPACITY) b->data[length] = '\0';
    return 0;
}

int yn_edfl_insert(struct yn_edfl_buffer *b, char value)
{
    if (!b || b->length >= YN_EDFL_CAPACITY) return -1;
    memmove(b->data + b->cursor + 1u, b->data + b->cursor,
            b->length - b->cursor);
    b->data[b->cursor++] = value;
    ++b->length;
    b->modified = 1;
    if (b->length < YN_EDFL_CAPACITY) b->data[b->length] = '\0';
    return 0;
}

int yn_edfl_backspace(struct yn_edfl_buffer *b)
{
    if (!b || !b->cursor) return -1;
    memmove(b->data + b->cursor - 1u, b->data + b->cursor,
            b->length - b->cursor);
    --b->cursor;
    --b->length;
    b->modified = 1;
    b->data[b->length] = '\0';
    return 0;
}

int yn_edfl_delete(struct yn_edfl_buffer *b)
{
    if (!b || b->cursor >= b->length) return -1;
    memmove(b->data + b->cursor, b->data + b->cursor + 1u,
            b->length - b->cursor - 1u);
    --b->length;
    b->modified = 1;
    b->data[b->length] = '\0';
    return 0;
}

void yn_edfl_left(struct yn_edfl_buffer *b)
{
    if (b && b->cursor) --b->cursor;
}

void yn_edfl_right(struct yn_edfl_buffer *b)
{
    if (b && b->cursor < b->length) ++b->cursor;
}

void yn_edfl_home(struct yn_edfl_buffer *b)
{
    if (b) b->cursor = line_start(b, b->cursor);
}

void yn_edfl_end(struct yn_edfl_buffer *b)
{
    if (b) b->cursor = line_end(b, b->cursor);
}

void yn_edfl_up(struct yn_edfl_buffer *b)
{
    if (!b) return;
    size_t start = line_start(b, b->cursor);
    if (!start) return;
    size_t column = column_at(b, b->cursor);
    size_t previous_end = start - 1u;
    size_t previous_start = line_start(b, previous_end);
    b->cursor = position_for_column(b, previous_start, column);
}

void yn_edfl_down(struct yn_edfl_buffer *b)
{
    if (!b) return;
    size_t end = line_end(b, b->cursor);
    if (end >= b->length) return;
    size_t column = column_at(b, b->cursor);
    b->cursor = position_for_column(b, end + 1u, column);
}

size_t yn_edfl_line_column(const struct yn_edfl_buffer *b)
{
    return b ? column_at(b, b->cursor) : 0;
}

size_t yn_edfl_line_count(const struct yn_edfl_buffer *b)
{
    if (!b) return 0;
    size_t lines = 1;
    for (size_t i = 0; i < b->length; ++i)
        if (b->data[i] == '\n') ++lines;
    return lines;
}

int yn_edfl_open(struct yn_edfl_buffer *b, yn_edfl_read_fn read_file,
                 void *context, const char *path)
{
    size_t length = 0;
    if (!b || !read_file || !path) return -1;
    if (read_file(context, path, b->data, sizeof(b->data), &length) != 0)
        return -1;
    if (length > sizeof(b->data)) return -1;
    b->length = length;
    b->cursor = 0;
    b->modified = 0;
    if (length < sizeof(b->data)) b->data[length] = '\0';
    return 0;
}

int yn_edfl_save(struct yn_edfl_buffer *b, yn_edfl_write_fn write_file,
                 void *context, const char *path)
{
    if (!b || !write_file || !path) return -1;
    if (write_file(context, path, b->data, b->length) != 0) return -1;
    b->modified = 0;
    return 0;
}
