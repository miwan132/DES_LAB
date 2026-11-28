#include "display.h"

static const uint8_t numbers[10] = {
    0b00000011,
    0b10011111,
    0b00100101,
    0b00001101,
    0b10011001,
    0b01001001,
    0b01000001,
    0b00011111,
    0b00000001,
    0b00001001
};

void display_init(void)
{
    DDRB |= 0b00000111;
    DDRD |= 0b11111100;
}


void set_digit(uint8_t number, uint8_t selected_pin)
{
    uint8_t segments = numbers[number];

	PORTB &= ~((1 << PORTB1) | (1 << PORTB2));
    PORTD = (PORTD & ~0b11111100) | ( (segments << 1) & 0b11111100);
	PORTB = (PORTB & ~0b00000001) | ( (segments >> 7) & 0b00000001 );

	if (selected_pin == 1) {PORTB |= (1 << PORTB1);}
	else if (selected_pin == 2) {PORTB |= (1 << PORTB2);}
}