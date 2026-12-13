#include "uart.h"

void uart_send(const char *slowo)
{
	while(*slowo != '\0')
	{
		while ( !(UCSR0A & (1 << UDRE0)) ); 				// czeka aż UDRE0 będzie 1 <=> bufor jest pusty
		UDR0 = *slowo;
		slowo++;
	}
}

void uart_init(void)
{
	UBRR0H = (UBRR_speed >> 8);								// prędkość
	UBRR0L = (UBRR_speed);									// prędkość
	UCSR0A = 0;
	UCSR0B = (1 << TXEN0) | (1 << RXEN0) | (1 << RXCIE0);	// włączenie TX, RX (oraz przetwania RX)
	UCSR0C = (1 << UCSZ01) | (1 << UCSZ00);
}