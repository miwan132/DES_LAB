#ifndef DISPLAY_H
#define DISPLAY_H

#include<avr/io.h>


void display_init(void);
void set_digit(uint8_t number, uint8_t selected_pin);

#endif