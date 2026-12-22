#include "cli.h"

#include <string.h>

#define PROMPT "> "

void cli_init(cli_t *cli, const cli_command_t *commands, uint8_t count, cli_putc_fn putc)
{
    memset(cli, 0, sizeof(*cli));
    cli->commands = commands;
    cli->command_count = count;
    cli->putc = putc;
    cli_puts(cli, PROMPT);
}

void cli_puts(cli_t *cli, const char *s)
{
    while (*s != '\0') {
        cli->putc(*s++);
    }
}

void cli_put_u32(cli_t *cli, uint32_t value)
{
    char digits[10];
    uint8_t n = 0;

    do {
        digits[n++] = (char)('0' + value % 10u);
        value /= 10u;
    } while (value != 0u);

    while (n > 0u) {
        cli->putc(digits[--n]);
    }
}

bool cli_parse_u32(const char *s, uint32_t *out)
{
    uint32_t value = 0;
    uint8_t base = 10;

    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) {
        base = 16;
        s += 2;
    }
    if (*s == '\0') {
        return false;
    }
    for (; *s != '\0'; s++) {
        uint8_t digit;

        if (*s >= '0' && *s <= '9') {
            digit = (uint8_t)(*s - '0');
        } else if (*s >= 'a' && *s <= 'f') {
            digit = (uint8_t)(*s - 'a' + 10);
        } else if (*s >= 'A' && *s <= 'F') {
            digit = (uint8_t)(*s - 'A' + 10);
        } else {
            return false;
        }
        if (digit >= base || value > (UINT32_MAX - digit) / base) {
            return false;
        }
        value = value * base + digit;
    }
    *out = value;
    return true;
}

/* Splits the line in place. Returns the word count, or CLI_ARGS_MAX + 1 if too many. */
static uint8_t split(char *line, char **argv)
{
    uint8_t argc = 0;

    for (;;) {
        while (*line == ' ' || *line == '\t') {
            line++;
        }
        if (*line == '\0') {
            return argc;
        }
        if (argc == CLI_ARGS_MAX) {
            return CLI_ARGS_MAX + 1u;
        }
        argv[argc++] = line;
        while (*line != '\0' && *line != ' ' && *line != '\t') {
            line++;
        }
        if (*line != '\0') {
            *line++ = '\0';
        }
    }
}

static void execute(cli_t *cli)
{
    char *argv[CLI_ARGS_MAX];
    uint8_t argc = split(cli->line, argv);

    if (argc == 0u) {
        return;
    }
    if (argc > CLI_ARGS_MAX) {
        cli_puts(cli, "error: too many arguments\r\n");
        return;
    }
    if (strcmp(argv[0], "help") == 0) {
        for (uint8_t i = 0; i < cli->command_count; i++) {
            cli_puts(cli, cli->commands[i].name);
            cli_puts(cli, " - ");
            cli_puts(cli, cli->commands[i].help);
            cli_puts(cli, "\r\n");
        }
        return;
    }
    for (uint8_t i = 0; i < cli->command_count; i++) {
        if (strcmp(argv[0], cli->commands[i].name) == 0) {
            cli->commands[i].run(cli, argc, argv);
            return;
        }
    }
    cli_puts(cli, "error: unknown command, try help\r\n");
}

void cli_input(cli_t *cli, char c)
{
    char previous = cli->last;

    cli->last = c;

    if (c == '\r' || c == '\n') {
        if (c == '\n' && previous == '\r') {
            return;
        }
        cli_puts(cli, "\r\n");
        if (cli->overflow) {
            cli_puts(cli, "error: line too long\r\n");
        } else {
            cli->line[cli->length] = '\0';
            execute(cli);
        }
        cli->length = 0;
        cli->overflow = false;
        cli_puts(cli, PROMPT);
    } else if (c == '\b' || c == 0x7F) {
        if (cli->length > 0u && !cli->overflow) {
            cli->length--;
            cli_puts(cli, "\b \b");
        }
    } else if ((c >= ' ' && c <= '~') || c == '\t') {
        if (cli->length < CLI_LINE_MAX - 1u) {
            cli->line[cli->length++] = c;
            cli->putc(c);
        } else {
            cli->overflow = true;
        }
    }
}
