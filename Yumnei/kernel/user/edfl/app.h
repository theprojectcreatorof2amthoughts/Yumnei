#ifndef YUMNEI_EDFL_APP_H
#define YUMNEI_EDFL_APP_H

#include "edfl.h"

#define YN_EDFL_KEY_LEFT  0x100
#define YN_EDFL_KEY_RIGHT 0x101
#define YN_EDFL_KEY_UP    0x102
#define YN_EDFL_KEY_DOWN  0x103
#define YN_EDFL_KEY_HOME  0x104
#define YN_EDFL_KEY_END   0x105
#define YN_EDFL_KEY_DELETE 0x106
#define YN_EDFL_KEY_SAVE  19
#define YN_EDFL_KEY_QUIT  17

struct yn_edfl_terminal {
    void *context;
    /* Return ASCII, one of YN_EDFL_KEY_*, or a negative value on input error. */
    int (*read_key)(void *context);
    /* Backend draws the buffer and status using the supplied logical cursor. */
    void (*draw)(void *context, const struct yn_edfl_buffer *buffer,
                 size_t cursor_line, size_t cursor_column,
                 size_t first_visible_line, const char *path,
                 int modified, const char *status);
};

/*
 * Run the editor event loop. Returns 0 after a clean quit, -1 on I/O failure,
 * and -2 when quit is requested with unsaved edits. The terminal adapter is
 * responsible for decoding platform key sequences and drawing the screen.
 */
int yn_edfl_run(struct yn_edfl_buffer *buffer, const char *path,
                struct yn_edfl_terminal *terminal,
                yn_edfl_write_fn write_file, void *file_context);

#endif
