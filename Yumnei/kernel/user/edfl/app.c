#include "app.h"

static void cursor_position(const struct yn_edfl_buffer *b,
                            size_t *line, size_t *column)
{
    size_t current_line = 0;
    size_t current_column = 0;
    for (size_t i = 0; i < b->cursor; ++i) {
        if (b->data[i] == '\n') {
            ++current_line;
            current_column = 0;
        } else {
            ++current_column;
        }
    }
    *line = current_line;
    *column = current_column;
}

static void redraw(struct yn_edfl_buffer *b, const char *path,
                   struct yn_edfl_terminal *terminal, const char *status,
                   size_t *first_visible)
{
    size_t line, column;
    cursor_position(b, &line, &column);
    if (line < *first_visible) *first_visible = line;
    if (line >= *first_visible + 22u)
        *first_visible = line - 21u;
    terminal->draw(terminal->context, b, line, column, *first_visible,
                   path, b->modified, status);
}

int yn_edfl_run(struct yn_edfl_buffer *b, const char *path,
                struct yn_edfl_terminal *terminal,
                yn_edfl_write_fn write_file, void *file_context)
{
    size_t first_visible = 0;
    const char *status = "Ctrl-S save | Ctrl-Q quit";
    int quit_pending = 0;

    if (!b || !path || !terminal || !terminal->read_key || !terminal->draw)
        return -1;

    redraw(b, path, terminal, status, &first_visible);
    for (;;) {
        int key = terminal->read_key(terminal->context);
        if (key < 0) return -1;

        if (quit_pending && key != YN_EDFL_KEY_QUIT) {
            quit_pending = 0;
            status = "Quit cancelled";
        }

        switch (key) {
        case YN_EDFL_KEY_LEFT: yn_edfl_left(b); break;
        case YN_EDFL_KEY_RIGHT: yn_edfl_right(b); break;
        case YN_EDFL_KEY_UP: yn_edfl_up(b); break;
        case YN_EDFL_KEY_DOWN: yn_edfl_down(b); break;
        case YN_EDFL_KEY_HOME: yn_edfl_home(b); break;
        case YN_EDFL_KEY_END: yn_edfl_end(b); break;
        case YN_EDFL_KEY_DELETE:
            if (yn_edfl_delete(b) != 0) status = "End of file";
            else status = " ";
            break;
        case 8:
        case 127:
            if (yn_edfl_backspace(b) != 0) status = "Start of file";
            else status = " ";
            break;
        case 10:
        case 13:
            if (yn_edfl_insert(b, '\n') != 0) status = "Buffer is full";
            else status = " ";
            break;
        case 9:
            for (unsigned i = 0; i < 4; ++i)
                if (yn_edfl_insert(b, ' ') != 0) {
                    status = "Buffer is full";
                    break;
                }
            break;
        case YN_EDFL_KEY_SAVE:
            if (!write_file || yn_edfl_save(b, write_file, file_context, path) != 0)
                status = "Save failed";
            else
                status = "Saved";
            break;
        case YN_EDFL_KEY_QUIT:
            if (!b->modified) return 0;
            if (quit_pending) return -2;
            quit_pending = 1;
            status = "Unsaved changes: press Ctrl-Q again to discard";
            break;
        default:
            if (key >= 32 && key <= 255) {
                if (yn_edfl_insert(b, (char)key) != 0)
                    status = "Buffer is full";
                else
                    status = " ";
            }
            break;
        }
        redraw(b, path, terminal, status, &first_visible);
    }
}
