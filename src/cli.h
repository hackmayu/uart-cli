/* Small line-based command interpreter with no heap use and no hardware access. */
#ifndef CLI_H
#define CLI_H

#include <stdbool.h>
#include <stdint.h>

#define CLI_LINE_MAX 48u /* including the terminating NUL */
#define CLI_ARGS_MAX 5u

typedef void (*cli_putc_fn)(char c);

typedef struct cli cli_t;

typedef struct {
    const char *name;
    const char *help;
    void (*run)(cli_t *cli, uint8_t argc, char **argv);
} cli_command_t;

struct cli {
    const cli_command_t *commands;
    uint8_t command_count;
    cli_putc_fn putc;
    char line[CLI_LINE_MAX];
    uint8_t length;
    bool overflow; /* line too long: discard it at the next Enter */
    char last;     /* previous character, so CR LF counts as one Enter */
};

void cli_init(cli_t *cli, const cli_command_t *commands, uint8_t count, cli_putc_fn putc);
void cli_input(cli_t *cli, char c);
void cli_puts(cli_t *cli, const char *s);
void cli_put_u32(cli_t *cli, uint32_t value);

/* Parses decimal or 0x-prefixed hex. Rejects empty, invalid and overflowing input. */
bool cli_parse_u32(const char *s, uint32_t *out);

#endif
