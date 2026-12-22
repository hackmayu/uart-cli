CFLAGS = -std=c99 -Wall -Wextra -Werror -Os -Isrc
SRC = src/cli.c src/ring_buffer.c
PORT = /dev/ttyACM0

.PHONY: test firmware flash clean

test:
	@mkdir -p build
	$(CC) $(CFLAGS) -fsanitize=address,undefined $(SRC) tests/test_uart_cli.c -o build/test
	./build/test

firmware:
	@mkdir -p build
	avr-gcc -mmcu=atmega328p -DF_CPU=16000000UL $(subst c99,gnu99,$(CFLAGS)) $(SRC) port/atmega328p/main.c -o build/uart-cli.elf
	avr-objcopy -O ihex build/uart-cli.elf build/uart-cli.hex
	avr-size build/uart-cli.elf

flash: firmware
	avrdude -p m328p -c arduino -b 115200 -P $(PORT) -U flash:w:build/uart-cli.hex

clean:
	rm -rf build
