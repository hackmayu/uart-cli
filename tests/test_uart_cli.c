#include <string.h>

#include "cli.h"
#include "ring_buffer.h"
#include "test.h"

static char out[1024];
static unsigned out_length;
static uint8_t seen_argc;
static char seen_arg[16];

static void capture(char c)
{
    if (out_length < sizeof(out) - 1u) {
        out[out_length++] = c;
        out[out_length] = '\0';
    }
}

static void cmd_echo(cli_t *cli, uint8_t argc, char **argv)
{
    (void)cli;
    seen_argc = argc;
    strcpy(seen_arg, argc > 1u ? argv[1] : "");
}

static const cli_command_t commands[] = {{"echo", "test command", cmd_echo}};

static void type(cli_t *cli, const char *s)
{
    out_length = 0;
    out[0] = '\0';
    seen_argc = 0;
    while (*s != '\0') {
        cli_input(cli, *s++);
    }
}

static unsigned count(const char *needle)
{
    unsigned n = 0;
    for (const char *p = out; (p = strstr(p, needle)) != NULL; p++) {
        n++;
    }
    return n;
}

static void test_ring_buffer(void)
{
    ring_buffer_t rb;
    uint8_t b = 0;

    rb_init(&rb);
    CHECK(!rb_get(&rb, &b));
    for (unsigned i = 0; i < RB_SIZE; i++) {
        CHECK(rb_put(&rb, (uint8_t)i));
    }
    CHECK(rb_count(&rb) == RB_SIZE);
    CHECK(!rb_put(&rb, 0xFF)); /* full: rejects, does not overwrite */
    for (unsigned i = 0; i < RB_SIZE; i++) {
        CHECK(rb_get(&rb, &b) && b == i);
    }
    CHECK(rb_count(&rb) == 0u);

    /* Order must survive the 8-bit indices wrapping at 256. */
    unsigned bad = 0;
    for (unsigned i = 0; i < 1000u; i++) {
        bad += !rb_put(&rb, (uint8_t)i);
        bad += !rb_put(&rb, (uint8_t)(i ^ 0x55u));
        bad += !rb_get(&rb, &b) || b != (uint8_t)i;
        bad += !rb_get(&rb, &b) || b != (uint8_t)(i ^ 0x55u);
    }
    CHECK(bad == 0u);
}

static void test_parse(void)
{
    uint32_t v = 7;

    CHECK(cli_parse_u32("0", &v) && v == 0u);
    CHECK(cli_parse_u32("4294967295", &v) && v == 4294967295u);
    CHECK(cli_parse_u32("0xFFffFFff", &v) && v == 4294967295u);
    v = 7;
    CHECK(!cli_parse_u32("4294967296", &v));
    CHECK(!cli_parse_u32("0x100000000", &v));
    CHECK(!cli_parse_u32("", &v));
    CHECK(!cli_parse_u32("0x", &v));
    CHECK(!cli_parse_u32("12a", &v));
    CHECK(!cli_parse_u32("-1", &v));
    CHECK(v == 7u); /* output untouched on failure */
}

static void test_cli(void)
{
    cli_t cli;
    char longline[CLI_LINE_MAX + 20u];

    cli_init(&cli, commands, 1, capture);

    type(&cli, "echo hi\r\n");
    CHECK(seen_argc == 2u && strcmp(seen_arg, "hi") == 0);
    CHECK(count("> ") == 1u); /* CR LF is a single Enter */

    type(&cli, "  echo\t  a  \n");
    CHECK(seen_argc == 2u && strcmp(seen_arg, "a") == 0);

    type(&cli, "ecjj\b\x7Fho ok\r");
    CHECK(seen_argc == 2u && strcmp(seen_arg, "ok") == 0);

    type(&cli, "\b\b\r"); /* backspace on an empty line */
    CHECK(count("error") == 0u);

    type(&cli, "nope\r");
    CHECK(count("unknown command") == 1u);

    type(&cli, "echo 1 2 3 4\r");
    CHECK(seen_argc == 5u);
    type(&cli, "echo 1 2 3 4 5\r");
    CHECK(seen_argc == 0u && count("too many arguments") == 1u);

    memset(longline, 'x', sizeof(longline));
    longline[sizeof(longline) - 2u] = '\r';
    longline[sizeof(longline) - 1u] = '\0';
    type(&cli, longline);
    CHECK(count("line too long") == 1u);
    type(&cli, "echo back\r"); /* recovers afterwards */
    CHECK(strcmp(seen_arg, "back") == 0);

    type(&cli, "help\r");
    CHECK(count("echo - test command") == 1u);

    out_length = 0;
    cli_put_u32(&cli, 0);
    cli_put_u32(&cli, 4294967295u);
    CHECK(strcmp(out, "04294967295") == 0);
}

int main(void)
{
    test_ring_buffer();
    test_parse();
    test_cli();
    return REPORT();
}
