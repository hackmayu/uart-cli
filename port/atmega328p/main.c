/*
 * Bare-metal port for the ATmega328P (Arduino Uno, 16 MHz): register access only.
 *   USART0  115200 8N1, interrupt-driven receive and transmit
 *   Timer0  1 ms tick
 *   PB5     on-board LED (D13)
 *   ADC     channels A0-A5
 */
#include <avr/interrupt.h>
#include <avr/io.h>
#include <avr/sleep.h>
#include <string.h>
#include <util/atomic.h>

#include "cli.h"
#include "ring_buffer.h"

#define BAUD 115200UL
/* Double-speed mode, rounded: gives UBRR = 16, a +2.1 % baud error at 16 MHz. */
#define UBRR_VALUE ((F_CPU + BAUD * 4UL) / (BAUD * 8UL) - 1UL)

static ring_buffer_t rx_buffer;
static ring_buffer_t tx_buffer;
static volatile uint32_t ticks_ms;
static volatile uint16_t rx_dropped;

ISR(USART_RX_vect)
{
    uint8_t byte = UDR0; /* reading UDR0 also clears the interrupt flag */

    if (!rb_put(&rx_buffer, byte)) {
        rx_dropped++;
    }
}

ISR(USART_UDRE_vect)
{
    uint8_t byte;

    if (rb_get(&tx_buffer, &byte)) {
        UDR0 = byte;
    } else {
        UCSR0B &= (uint8_t)~_BV(UDRIE0); /* nothing left: stop this interrupt */
    }
}

ISR(TIMER0_COMPA_vect)
{
    ticks_ms++;
}

static void uart_putc(char c)
{
    while (!rb_put(&tx_buffer, (uint8_t)c)) {
        /* queue full: the UDRE interrupt is draining it */
    }
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
    {
        UCSR0B |= _BV(UDRIE0);
    }
}

static void hardware_init(void)
{
    DDRB |= _BV(PB5);

    UBRR0 = (uint16_t)UBRR_VALUE;
    UCSR0A = _BV(U2X0);
    UCSR0C = _BV(UCSZ01) | _BV(UCSZ00);
    UCSR0B = _BV(RXEN0) | _BV(TXEN0) | _BV(RXCIE0);

    TCCR0A = _BV(WGM01); /* CTC: 16 MHz / 64 / 250 = 1 kHz */
    OCR0A = 249;
    TIMSK0 = _BV(OCIE0A);
    TCCR0B = _BV(CS01) | _BV(CS00);

    ADCSRA = _BV(ADEN) | _BV(ADPS2) | _BV(ADPS1) | _BV(ADPS0); /* 125 kHz */
}

static void cmd_led(cli_t *cli, uint8_t argc, char **argv)
{
    if (argc == 2u && strcmp(argv[1], "on") == 0) {
        PORTB |= _BV(PB5);
    } else if (argc == 2u && strcmp(argv[1], "off") == 0) {
        PORTB &= (uint8_t)~_BV(PB5);
    } else {
        cli_puts(cli, "usage: led on|off\r\n");
    }
}

static void cmd_adc(cli_t *cli, uint8_t argc, char **argv)
{
    uint32_t channel;

    if (argc != 2u || !cli_parse_u32(argv[1], &channel) || channel > 5u) {
        cli_puts(cli, "usage: adc 0-5\r\n");
        return;
    }
    ADMUX = (uint8_t)(_BV(REFS0) | channel);
    ADCSRA |= _BV(ADSC);
    while (ADCSRA & _BV(ADSC)) {
    }
    cli_put_u32(cli, ADC);
    cli_puts(cli, "\r\n");
}

static void cmd_stats(cli_t *cli, uint8_t argc, char **argv)
{
    uint32_t now;
    uint16_t dropped;

    (void)argc;
    (void)argv;
    /* Multi-byte values are not read atomically on an 8-bit CPU. */
    ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
    {
        now = ticks_ms;
        dropped = rx_dropped;
    }
    cli_puts(cli, "uptime_ms ");
    cli_put_u32(cli, now);
    cli_puts(cli, "\r\nrx_dropped ");
    cli_put_u32(cli, dropped);
    cli_puts(cli, "\r\n");
}

static const cli_command_t commands[] = {
    {"led", "led on|off", cmd_led},
    {"adc", "adc 0-5, read an analog pin", cmd_adc},
    {"stats", "uptime and dropped bytes", cmd_stats},
};

int main(void)
{
    static cli_t cli;
    uint8_t byte;

    rb_init(&rx_buffer);
    rb_init(&tx_buffer);
    hardware_init();
    sei();
    cli_init(&cli, commands, sizeof(commands) / sizeof(commands[0]), uart_putc);

    for (;;) {
        while (rb_get(&rx_buffer, &byte)) {
            cli_input(&cli, (char)byte);
        }
        set_sleep_mode(SLEEP_MODE_IDLE);
        sleep_mode(); /* woken by the UART or by the 1 ms tick */
    }
}
