# 🖥️ UART Command Line for the ATmega328P

[![CI](https://github.com/hackmayu/uart-cli/actions/workflows/ci.yml/badge.svg)](https://github.com/hackmayu/uart-cli/actions/workflows/ci.yml)
![Language](https://img.shields.io/badge/language-C-blue)
![MCU](https://img.shields.io/badge/MCU-ATmega328P-green)
![Bare metal](https://img.shields.io/badge/bare%20metal-no%20Arduino%20libraries-orange)

A small command interpreter in C for the microcontroller on the Arduino Uno. Type a command over serial and the board runs it. The firmware works directly with the hardware registers and uses no Arduino libraries.

```text
> led on
> adc 0
512
> stats
uptime_ms 48211
rx_dropped 0
```

**Contents:** [Features](#-features) · [Architecture](#%EF%B8%8F-architecture) · [Key design decisions](#-key-design-decisions) · [Commands](#%EF%B8%8F-commands) · [Build and run](#-build-and-run) · [Testing](#-testing) · [Status](#-status)

## ✨ Features

- Interrupt-driven receive **and** transmit
- Lock-free ring buffers between the interrupts and the main loop
- Line editing with backspace, and clear errors for bad input
- No heap: about 2.6 KB of flash and 458 bytes of static RAM
- The CPU sleeps when there is nothing to do
- The parser and buffer have no hardware code, so they are tested on a PC

## 🏗️ Architecture

### Layers

```mermaid
flowchart TB
    subgraph APP["Application: port/atmega328p/main.c"]
        CMD["Commands: led, adc, stats"]
    end
    subgraph CORE["Portable core: src/ (no hardware access)"]
        CLI["cli.c<br/>line editor and parser"]
        RB["ring_buffer.c<br/>byte queue"]
    end
    subgraph PORT["Hardware port: port/atmega328p/main.c"]
        ISR["uart_putc() and<br/>interrupt handlers"]
        INIT["USART, Timer0, ADC, GPIO setup"]
    end
    HW["ATmega328P registers"]

    CLI -->|calls| CMD
    CLI -->|output through a function pointer| ISR
    ISR --> RB
    CMD --> HW
    ISR --> HW
    INIT --> HW
```

### Data flow

```mermaid
flowchart TB
    PC["PC terminal<br/>115200 8N1"]
    RXI["USART_RX<br/>interrupt"]
    RXB[("RX ring buffer<br/>64 bytes")]
    MAIN["Main loop"]
    CLI["Command parser"]
    RUN["Command"]
    TXB[("TX ring buffer<br/>64 bytes")]
    TXI["USART_UDRE<br/>interrupt"]

    PC -->|RX pin| RXI --> RXB --> MAIN --> CLI --> RUN
    CLI -->|echo, prompt, errors| TXB
    RUN -->|results| TXB
    TXB --> TXI -->|TX pin| PC
```

### What happens when you type `led on`

```mermaid
sequenceDiagram
    actor U as User
    participant R as RX interrupt
    participant B as RX ring buffer
    participant M as Main loop
    participant C as Parser
    participant L as LED (PB5)

    Note over M: CPU asleep
    loop each character
        U->>R: byte arrives
        R->>B: rb_put()
        Note over M: interrupt wakes the CPU
        M->>B: rb_get()
        M->>C: cli_input()
        C-->>U: echo through the TX buffer
    end
    U->>C: Enter
    C->>C: split into "led" and "on"
    C->>L: cmd_led() sets the pin high
    C-->>U: new prompt
```

### Project layout

```text
uart-cli/
├── src/
│   ├── ring_buffer.c/.h     byte queue
│   └── cli.c/.h             line editor, argument splitter, number parser
├── port/atmega328p/
│   └── main.c               registers, interrupts, commands
├── tests/
│   ├── test.h               minimal test macros
│   └── test_uart_cli.c      unit tests
├── .github/workflows/ci.yml runs the tests on every push
└── Makefile
```

## 🧠 Key design decisions

### Why the ring buffer needs no locks

Each buffer has exactly one producer and one consumer:

| Buffer | Producer (writes `head`) | Consumer (writes `tail`) |
|---|---|---|
| RX | Receive interrupt | Main loop |
| TX | Main loop | Transmit interrupt |

Each index has a single writer and is one byte, so an 8-bit CPU reads and writes it atomically. The producer stores the data **before** moving `head`, so the consumer never sees a slot that isn't filled yet.

The indexes count freely and wrap at 256. As the size is a power of two, `head - tail` is always the fill level and all 64 slots can be used:

```text
 tail = 3                head = 9          count = 9 - 3 = 6
    v                       v
[ ][ ][ ][A][B][C][D][E][F][ ][ ] ...      slot = index & 63
```

### Other choices

| Decision | Reason |
|---|---|
| Interrupts only move bytes | They stay short; parsing happens in the main loop |
| A full RX buffer rejects new bytes and counts them | Data loss is visible in `stats` instead of silent |
| The transmit interrupt switches itself off when its queue is empty | Otherwise it would fire continuously |
| `stats` copies its counters inside an atomic block | 16-bit and 32-bit values take several instructions to read on an 8-bit CPU |
| Number parsing checks for overflow | `4294967296` is rejected instead of becoming 0 |
| Double-speed UART mode | At 16 MHz it gives a +2.1% baud error at 115200 |

## ⌨️ Commands

| Command | What it does |
|---|---|
| `help` | Lists the commands |
| `led on` / `led off` | Switches the on-board LED (D13) |
| `adc 0` to `adc 5` | Reads an analog pin, 0 to 1023 |
| `stats` | Shows uptime in milliseconds and dropped bytes |

**Add your own** by writing a function and adding one line to the table in `main.c`:

```c
static void cmd_hello(cli_t *cli, uint8_t argc, char **argv)
{
    (void)argc;
    (void)argv;
    cli_puts(cli, "hello\r\n");
}

static const cli_command_t commands[] = {
    /* ... */
    {"hello", "say hello", cmd_hello},
};
```

Lines can be up to 47 characters with 5 words.

## 🔧 Build and run

You need an Arduino Uno, a USB cable, `avr-gcc`, `avr-libc` and `avrdude`.

```sh
make firmware                   # compile
make flash PORT=/dev/ttyACM0    # upload
```

Open a serial terminal at **115200 baud, 8N1** and type `help`.

## ✅ Testing

```sh
make test
```

The tests run on a PC with no board. They cover the ring buffer (full, empty, wrap-around) and the parser (editing, long lines, too many arguments, number limits). GitHub Actions runs them on every push.

## 📌 Status

The unit tests pass and the firmware compiles without warnings. **It has not been run on a board yet.**
