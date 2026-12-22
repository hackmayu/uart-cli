# UART command line for the ATmega328P

A small serial command interpreter in C for the Arduino Uno's microcontroller. It uses registers directly, with no Arduino libraries.

```text
> led on
> adc 0
512
> stats
uptime_ms 48211
rx_dropped 0
```

## How it works

```text
RX pin -> USART_RX interrupt -> ring buffer -> main loop -> command parser -> command
TX pin <- USART_UDRE interrupt <- ring buffer <-------------------------------- output
```

- **Ring buffer** (`src/ring_buffer.c`): one producer and one consumer, so it needs no locks. Each index is a single byte with one writer, which makes access atomic on an 8-bit CPU. When full, it rejects new bytes and the firmware counts them.
- **Parser** (`src/cli.c`): line editing, argument splitting and number parsing with overflow checks. It uses fixed buffers, no heap, and doesn't touch hardware, so it can be tested on a PC.
- **Port** (`port/atmega328p/main.c`): USART, Timer0, ADC and GPIO setup, plus the interrupt handlers. The CPU sleeps when there is nothing to do.

The firmware uses about 2.6 KB of flash and 458 bytes of static RAM.

## Build

```sh
make test       # unit tests on a PC
make firmware   # needs avr-gcc and avr-libc
make flash PORT=/dev/ttyACM0
```

Connect at 115200 baud, 8N1, and type `help`.

## Status

The unit tests pass and the firmware compiles without warnings. It has not been run on a board yet.
