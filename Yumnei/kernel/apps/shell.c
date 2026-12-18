#include "kernel/apps/capp.h"
#include "kernel/apps/capp_format.h"
#include "kernel/drivers/console.h"
#include "kernel/fs/vfs.h"
#include "kernel/shell/string.h"

#define SHELL_MAX_ARGS 4
#define SHELL_LINE_MAX 160

static void sh_write(const capp_context_t *ctx, const char *text) { ctx->write(text); }
static void sh_writeln(const capp_context_t *ctx, const char *text) { ctx->writeln(text); }

static int tokenize(char *line, const char **argv)
{
    int argc = 0;
    char *p = line;
    while (*p && argc < SHELL_MAX_ARGS) {
        while (*p == ' ' || *p == '\t') *p++ = '\0';
        if (!*p) break;
        argv[argc++] = p;
        while (*p && *p != ' ' && *p != '\t') ++p;
    }
    return argc;
}

static bool has_suffix_ci(const char *name, const char *suffix)
{
    u32 a = shell_strlen(name), b = shell_strlen(suffix);
    return a >= b && shell_streq_ci(name + a - b, suffix);
}

static bool safe_program_name(const char *name)
{
    if (!name || !*name || shell_strlen(name) > 96u) return false;
    for (const char *p = name; *p; ++p)
        if (*p == '/' || *p == '\\' || *p == ':' || *p == ' ' || *p == '\t')
            return false;
    return true;
}

static void shell_help(const capp_context_t *ctx)
{
    sh_writeln(ctx, "Commands:");
    sh_writeln(ctx, "  ls [path]             list a directory");
    sh_writeln(ctx, "  cd <path>             change directory");
    sh_writeln(ctx, "  pwd                   print current directory");
    sh_writeln(ctx, "  cfl <file> /exf       install a packaged app into /exf");
    sh_writeln(ctx, "  cmdchk <name>         execute an installed /exf program");
    sh_writeln(ctx, "  cat <file>            print a text file");
    sh_writeln(ctx, "  lsf <file>            print a file with line numbers");
    sh_writeln(ctx, "  ./<program>           execute a packaged .capp program");
    sh_writeln(ctx, "  whoami, uname         show session and system identity");
    sh_writeln(ctx, "  echo                  print text");
    sh_writeln(ctx, "  clear                 clear the screen");
    sh_writeln(ctx, "  help                  show this help");
    sh_writeln(ctx, "  exit                  keep the system shell running");
}

static void list_entry(const char *line) { console_write(line); console_write("\n"); }

static void shell_list(const char *path)
{
    vfs_list_dir(path && *path ? path : vfs_cwd(), list_entry);
}

static void append_text(char *dst, u32 capacity, const char *text)
{
    u32 length = shell_strlen(dst);
    if (length >= capacity) return;
    shell_copy(dst + length, capacity - length, text);
}

static void shell_execute(const char *argument, bool installed)
{
    char filename[112];
    char path[144];
    const char *name = argument;

    if (!installed && shell_starts_with_ci(name, "./")) name += 2;
    if (!safe_program_name(name)) {
        console_write("execute: use a simple program name\n");
        return;
    }

    u32 length = shell_strlen(name);
    if (has_suffix_ci(name, ".capp")) {
        shell_copy(filename, sizeof(filename), name);
    } else {
        if (length + 6u > sizeof(filename)) {
            console_write("execute: name too long\n");
            return;
        }
        shell_copy(filename, sizeof(filename), name);
        append_text(filename, sizeof(filename), ".capp");
    }

    if (installed) {
        shell_copy(path, sizeof(path), "HDD:/APPS/");
        append_text(path, sizeof(path), filename);
        console_write(path);
    } else {
        shell_copy(path, sizeof(path), filename);
        console_write(path);
    }
    console_write("\n");

    int status = capp_exec(path, 1, (const char *const[]){ path });
    if (status != 0) {
        console_write("cmdchk: program not found, invalid, or exited with status ");
        char number[24];
        shell_format_u64(number, sizeof(number), "", (u32)status);
        console_write(number);
        console_write("\n");
    }
}

static void shell_install_copy(const char *source, const char *destination)
{
    if (!shell_streq_ci(destination, "/exf")) {
        console_write("cfl: destination must be /exf\n");
        return;
    }
    if (capp_install(source) != 0) {
        console_write("cfl: copy failed (source is not a packaged .capp or /exf is unavailable)\n");
        return;
    }
    console_write("cfl: copied ");
    console_write(source);
    console_write(" -> /exf\n");
}

static const char *shell_resolve_path(const char *path)
{
    if (shell_streq_ci(path, "/")) return "A:/";
    if (shell_streq_ci(path, "/exf")) return "HDD:/APPS";
    return path;
}

static void shell_cat(const char *path)
{
    u32 size = 0;
    const unsigned char *data = vfs_read_file(path, &size);
    if (!data) {
        if (shell_streq_ci(path, "README.TXT")) {
            console_write("A:/ is the RAM drive; packaged .capp apps are in A:/BIN.\n");
            console_write("HDD:/APPS stores apps installed on the persistent data disk.\n");
            console_write("Use cfl <app.capp> /exf, then cmdchk <app>.\n");
            return;
        }
        console_write("cat: file not found or not a readable HDD text file\n");
        return;
    }
    for (u32 i = 0; i < size; ++i) console_write_char((char)data[i]);
    if (!size || data[size - 1u] != '\n') console_write("\n");
}

static void shell_list_file(const char *path)
{
    u32 size = 0;
    const unsigned char *data = vfs_read_file(path, &size);
    if (!data) {
        console_write("lsf: file not found or not a readable HDD text file\n");
        return;
    }
    u32 line_number = 1, start = 0;
    for (u32 i = 0; i <= size; ++i) {
        if (i == size || data[i] == '\n') {
            char number[24];
            shell_format_u64(number, sizeof(number), "", line_number++);
            console_write(number);
            console_write("  ");
            for (u32 j = start; j < i; ++j) console_write_char((char)data[j]);
            console_write("\n");
            start = i + 1u;
        }
    }
}

static void shell_echo(const capp_context_t *ctx, const char **argv, int argc)
{
    for (int i = 1; i < argc; ++i) {
        if (i > 1) sh_write(ctx, " ");
        sh_write(ctx, argv[i]);
    }
    sh_write(ctx, "\n");
}

static void execute_line(const capp_context_t *ctx, int argc, const char **argv)
{
    const char *arg = argc > 1 ? argv[1] : NULL;

    if (shell_streq_ci(argv[0], "help")) shell_help(ctx);
    else if (shell_streq_ci(argv[0], "ls")) shell_list(arg ? shell_resolve_path(arg) : vfs_cwd());
    else if (shell_streq_ci(argv[0], "cd")) {
        if (!arg || !vfs_chdir(shell_resolve_path(arg))) sh_writeln(ctx, "cd: directory not found");
    } else if (shell_streq_ci(argv[0], "pwd")) sh_writeln(ctx, vfs_cwd());
    else if (shell_streq_ci(argv[0], "cfl")) {
        if (argc != 3) sh_writeln(ctx, "Usage: cfl <file> /exf");
        else shell_install_copy(argv[1], argv[2]);
    } else if (shell_streq_ci(argv[0], "cmdchk")) {
        if (argc != 2) sh_writeln(ctx, "Usage: cmdchk <name>");
        else shell_execute(argv[1], true);
    } else if (shell_streq_ci(argv[0], "cat")) {
        if (!arg) sh_writeln(ctx, "Usage: cat <file>");
        else shell_cat(shell_resolve_path(arg));
    } else if (shell_streq_ci(argv[0], "lsf")) {
        if (!arg) sh_writeln(ctx, "Usage: lsf <file>");
        else shell_list_file(shell_resolve_path(arg));
    } else if (shell_streq_ci(argv[0], "whoami")) sh_writeln(ctx, "root");
    else if (shell_streq_ci(argv[0], "uname")) sh_writeln(ctx, "Yumnei 1.2 x86");
    else if (shell_streq_ci(argv[0], "echo")) shell_echo(ctx, argv, argc);
    else if (shell_streq_ci(argv[0], "clear")) console_clear();
    else if (shell_streq_ci(argv[0], "exit")) sh_writeln(ctx, "The system shell cannot be exited.");
    else if (shell_starts_with_ci(argv[0], "./")) shell_execute(argv[0], false);
    else {
        sh_write(ctx, "Unknown command: ");
        sh_writeln(ctx, argv[0]);
    }
}

int shell_app_main(const capp_context_t *ctx)
{
    char line[SHELL_LINE_MAX];
    const char *argv[SHELL_MAX_ARGS];

    sh_writeln(ctx, "");
    sh_writeln(ctx, "Yumnei V1.2");
    sh_writeln(ctx, "Distributed by YNU Systems");
    sh_writeln(ctx, "Native x86 shell. Type help.");
    for (;;) {
        sh_write(ctx, "root$user: ");
        u32 pos = 0;
        for (;;) {
            char c = ctx->readchar();
            if (c == '\n' || c == '\r') {
                line[pos] = '\0';
                sh_write(ctx, "\n");
                break;
            }
            if (c == '\b' || (u8)c == 0x7Fu) {
                if (pos) {
                    --pos;
                    sh_write(ctx, "\b \b");
                }
            } else if ((u8)c >= 32u && pos < SHELL_LINE_MAX - 1u) {
                line[pos++] = c;
                ctx->write_char(c);
            }
        }
        if (pos) {
            char input[SHELL_LINE_MAX];
            shell_copy(input, sizeof(input), line);
            int argc = tokenize(input, argv);
            if (argc) execute_line(ctx, argc, argv);
        }
    }
}
