#include <stdint.h>
#include <stddef.h>
#include "../..//kernel/drivers/console.h"
#include "../../kernel/drivers/keyboard.h"

#define MB2_BOOT_MAGIC 0x36d76289u
#define SHELL_LINE_MAX 160u

static int equal(const char *a, const char *b)
{
    while (*a && *b) {
        char x = *a++, y = *b++;
        if (x >= 'A' && x <= 'Z') x = (char)(x + ('a' - 'A'));
        if (y >= 'A' && y <= 'Z') y = (char)(y + ('a' - 'A'));
        if (x != y) return 0;
    }
    return *a == *b;
}

static void print_help(void)
{
    console_write("Commands:\n");
    console_write("  help       show commands\n");
    console_write("  uname      show Yumnei build architecture\n");
    console_write("  whoami     show current session\n");
    console_write("  echo TEXT  print text\n");
    console_write("  clear      clear VGA display\n");
    console_write("  exit       keep the system shell running\n");
}

static void run_command(char *line)
{
    char *arg = line;
    while (*arg && *arg != ' ' && *arg != '\t') ++arg;
    if (*arg) *arg++ = '\0';
    while (*arg == ' ' || *arg == '\t') ++arg;

    if (equal(line, "help")) {
        print_help();
    } else if (equal(line, "uname")) {
        console_write("Yumnei 2.1 i686\n");
    } else if (equal(line, "whoami")) {
        console_write("root\n");
    } else if (equal(line, "echo")) {
        console_write(arg);
        console_write("\n");
    } else if (equal(line, "clear")) {
        console_clear();
    } else if (equal(line, "exit")) {
        console_write("The system shell cannot be exited.\n");
    } else {
        console_write("Unknown command: ");
        console_write(line);
        console_write("\n");
    }
}

void kernel32_main(uint32_t multiboot_magic, uint32_t multiboot_info)
{
    (void)multiboot_info;
    console_init();
    console_write("\nYumnei V2.1\nDistributed by YNU Systems\n");
    console_write("i686 protected-mode kernel started.\n");

    if (multiboot_magic != MB2_BOOT_MAGIC) {
        console_write("Fatal: invalid Multiboot2 handoff.\n");
        for (;;) __asm__ volatile("cli; hlt");
    }

    keyboard_init();
    console_write("VGA console and PS/2 keyboard ready.\n");
    console_write("i686 bootstrap shell. Type help.\n");

    for (;;) {
        char line[SHELL_LINE_MAX];
        size_t pos = 0;
        console_write("root$user: ");
        for (;;) {
            char c = keyboard_getchar();
            if (c == '\n' || c == '\r') {
                console_write("\n");
                line[pos] = '\0';
                break;
            }
            if (c == '\b' || (uint8_t)c == 0x7fu) {
                if (pos) {
                    --pos;
                    console_write("\b \b");
                }
                continue;
            }
            if ((uint8_t)c >= 32u && pos < sizeof(line) - 1u) {
                line[pos++] = c;
                console_write_char(c);
            }
        }
        if (pos) run_command(line);
    }
}
