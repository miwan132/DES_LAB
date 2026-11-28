#ifndef KEYPAD_H
#define KEYPAD_H

#include <avr/io.h>

void keypad_init(void);
uint8_t keypad_position(void);

#endif