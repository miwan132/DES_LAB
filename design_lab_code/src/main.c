#include <stdint.h>
#include <stdlib.h>
#include <avr/io.h>
#include <avr/interrupt.h>
#include <util/atomic.h>
#include <stdio.h>
#include <string.h>

#include "bmp280.h"
//#include "twi1.h"
#include "uart.h"
#include "keypad.h"
#include "display.h"
//#include "fatfs/sdcard.h"
#include "fatfs/ff.h"

static volatile uint8_t display_tens = 0;	// zmienna do wyświetlania dziesiątek temperatury na wyświetlaczu 7-seg
static volatile uint8_t display_ones = 0;	// zmienna do wyświetlania jedności temperatury na wyświetlaczu 7-seg
static volatile uint8_t sensor_event = 0; 	// flaga od sensora dla main
static volatile uint8_t key_event = 0;		// flaga od klawiatury dla main
static volatile uint8_t key_code = 0;		// kod naciśniętego klawisza
static volatile uint8_t cmd_ready = 0;
static volatile char rx_buff[32];
static uint8_t sd_state = 0;
static volatile uint16_t sensor_strobe = 1;
static uint32_t nr = 0;


static FATFS fs;
static FIL plik;

static void dopisz_pomiar (int32_t temp, uint32_t cisnienie)
{
	nr++;
    char linia[32];
    UINT zapisano;
    int32_t abs_t = labs(temp);
    const char *znak = (temp < 0) ? "-" : "";

    int dl = snprintf(linia, sizeof(linia), "%lu;%s%ld.%02ld;%lu\r\n", nr, znak, abs_t / 100, abs_t % 100, cisnienie);
    f_write (&plik, linia, (UINT)dl, &zapisano);
}


void system_timer_init(void)
{
	TCCR2A = (1 << WGM21);		/* CTC */
    TCCR2B = 0;
    TCNT2 = 0;
    OCR2A = 249;				/* 1 kHz przy F_CPU=16 MHz, preskalerze 64 */
    TIFR2 = (1 << OCF2A);
    TIMSK2 = (1 << OCIE2A);
    TCCR2B = (1 << CS22);		/* preskaler 64 */
}

// INICJALIZACJA KARTY SD ----------------------------------------------------------------------------------------------
void file_init(void)
{
    FRESULT sd_res = f_mount(&fs, "", 1);
    if (sd_res == FR_OK) 
	{
        sd_res = f_open(&plik, "DANE.CSV", FA_WRITE | FA_OPEN_APPEND);	// Otwórz lub utwórz plik DANE.CSV w trybie dopisywania
        if (sd_res == FR_OK)
		{
            if (f_size(&plik) == 0)										// Jeśli plik jest pusty (nowy), dopisz nagłówek kolumn dla Excela
			{
                UINT bw;
                f_write(&plik, "Nr;Temp_C;Cisnienie_Pa\r\n", 24, &bw);
            }

            f_close(&plik);												// OBOWIĄZKOWE: zamknij plik, aby zapisać jego nowy rozmiar w FAT32
			sd_state = 1;
			uart_send("SD OK\r\n");
        }
		else
		{
			uart_send("SD FAIL\r\n");
			sd_state = 0;
		}
    }
	else
	{
		uart_send("SD FAIL\r\n");
		sd_state = 0;
	}
}

// TIMER ---------------------------------------------------------------------------------------------------------------
ISR(TIMER2_COMPA_vect)
{
	static uint8_t digit = 0;
	static uint16_t ktimer = 0;
	static uint16_t stimer = 0;
	static uint16_t key_cooldown_counter = 0;
	static uint16_t i = 0;

	static uint8_t key_candidate = 0;			// kandydat na kod naciśniętego klawisza
	static uint8_t debounce_count = 0;			// licznik przerwań dla debouncingu klawiatury
	static uint8_t key_cooldown = 0;			// flaga blokady klawiatury po naciśnięciu klawisza

    if (digit == 0)								// przerwanie wyświetlacza 1 ms
    {
		set_digit(display_tens, 1);
		digit = 1;
	}
    else
    {
		set_digit(display_ones, 2);
		digit = 0;
	}

	if (++i >= 1000)
	{
		i = 0;
		stimer++;
	}

	if (stimer >= sensor_strobe && sensor_event == 0)	// przerwanie sensora co x sekund
	{
		sensor_event = 1;
		stimer = 0;
	}

	if (++ktimer >= 10)							// przerwanie klawiatury co 10 ms
	{
		ktimer = 0;
		uint8_t test;
		test = keypad_position();

		if (test != 0 && key_cooldown == 0)
		{
			if (key_candidate == test && debounce_count < 6) debounce_count++;
			else if(key_candidate != test)
			{
				key_candidate = test;
				debounce_count = 0;
			}
			else
			{
				key_code = key_candidate;
				key_event = 1;
				key_cooldown = 1;
				debounce_count = 0;
			}
		}
		else if (test == 0 && key_cooldown == 1)
		{
			key_cooldown_counter++;
			if (key_cooldown_counter >= 10)
			{
				key_cooldown = 0;
				key_cooldown_counter = 0;
			}
		}
		else
		{
			key_candidate = 0;
			debounce_count = 0;
		}
	}
}

// PRZERWANIE UART_RX --------------------------------------------------------------------------------------------------
ISR(USART0_RX_vect)
{
	uint8_t rx_curr_sign = 0;
	static uint8_t idx = 0;
	static uint8_t overflow = 0;
	rx_curr_sign = UDR0;

	if (!overflow)
	{
		if (!cmd_ready)
		{
			if (rx_curr_sign == '\r') {}
			else if (rx_curr_sign == '\n')
			{
				if (idx > 0)
				{
					rx_buff[idx] = '\0';
					idx = 0;
					cmd_ready = 1;
				}
			}
			else
			{
				if (idx < 31)
				{
					rx_buff[idx] = rx_curr_sign;
					idx++;
				}
				else overflow = 1;
			}
		}
	}
	else
	{
		if (rx_curr_sign == '\n')
		{
			idx = 0;
			overflow = 0;
		}
	}
}

int main(void)
{
	// SETUP -----------------------------------------------------------------------------------------------------------
	int32_t temperature_c = 0;
	uint32_t pressure_pa = 0;
	int8_t bmp280_status = bmp280_port_init();
	uint8_t save_event = 0;
	FRESULT sd_res = FR_NOT_READY;

	uart_init();
	keypad_init();
	display_init();

	if (bmp280_status == BMP280_OK) uart_send("BMP280 OK\r\n");
	else
	{
		uart_send("BMP280 init error: ");

		char error_text[6];
		itoa(bmp280_status, error_text, 10);
		uart_send(error_text);
		uart_send("\r\n");
	}

	file_init();
	system_timer_init();
	sei();

	// =========================================================
	// KONIEC SETUPU, POCZĄTEK GŁÓWNEJ PĘTLI PROGRAMU
	// =========================================================

	while (1)
	{
		// UART_RX EVENT -----------------------------------------------------------------------------------------------
		if (cmd_ready)
		{
			char command[32];
			for (uint8_t i = 0; i < 32; i++) command[i] = rx_buff[i];
			
			cmd_ready = 0;
			uart_send("Command received: ");
			uart_send(command);
			uart_send("\r\n");

			if (!strcmp(command,"READ")) sensor_event = 1;
			else if (!strcmp(command,"SD_SAVE")) save_event = 1;
			else if (!strcmp(command,"PING")) uart_send("PONG\r\n");
			else if (!strcmp(command,"STATUS"))
			{
				if (bmp280_status == BMP280_OK) uart_send("BMP280 OK\r\n");
				else uart_send("BMP280 FAIL\r\n");

				if (sd_state) uart_send("SD OK\r\n");
				else uart_send("SD_FAIL\r\n");
			}
			else if (!strcmp(command,"SD_STATUS"))
			{
				if (sd_state)
				{
					sd_res = f_open(&plik, "DANE.CSV", FA_OPEN_EXISTING | FA_READ);
        			if (sd_res == FR_OK)
					{
            			f_close(&plik);												// OBOWIĄZKOWE: zamknij plik, aby zapisać jego nowy rozmiar w FAT32
						uart_send("SD OK\r\n");
        			}
					else
					{
						uart_send("SD FAIL\r\n");
						sd_state = 0;
					}
				}
				else uart_send("SD_FAIL\r\n");
			}
			else if (!strcmp(command,"SD_INIT")) file_init();
			else if (!strcmp(command,"SD_UNMOUNT"))
			{
				f_unmount("");
				sd_state = 0;
				uart_send("Karta odmontowana\r\n");
			}
			else if (!strncmp(command, "RATE=", 5))
			{
				sensor_strobe = atoi(command + 5);
				char line[32];
				snprintf(line, sizeof(line), "New sensor rate: %lus\r\n",
					(unsigned long)sensor_strobe);
				uart_send(line);
			}
			else if (!strcmp(command, "SD_CLEAR"))
			{
				if (sd_state)
				{
					sd_res = f_open(&plik, "DANE.CSV", FA_CREATE_ALWAYS | FA_WRITE);
					if (sd_res == FR_OK)
					{
						nr = 0;
            			f_close(&plik);												// OBOWIĄZKOWE: zamknij plik, aby zapisać jego nowy rozmiar w FAT32
						file_init();
						uart_send("FILE CLEARED\r\n");
        			}
					else
					{
						uart_send("CLEAR FAILED\r\n");
						sd_state = 0;
					}


				}
				else uart_send("SD_FAIL\r\n");
			}
			else uart_send("Unknown command\r\n");
		}

		// OKRESOWY ODCZYT DANYCH --------------------------------------------------------------------------------------
		if (sensor_event)
		{
			sensor_event = 0;
			if (bmp280_status == BMP280_OK)
			{
				int8_t bmp280_read_status = bmp280_port_read(&temperature_c, &pressure_pa);

				if (bmp280_read_status == BMP280_OK)
				{
					int32_t abs_t = labs(temperature_c);
					int16_t calkowita = (int16_t)(temperature_c / 100);

					ATOMIC_BLOCK(ATOMIC_RESTORESTATE)
					{
						display_tens = (uint8_t)(calkowita / 10);
						display_ones = (uint8_t)(calkowita % 10);
					}

					char line[48];
					snprintf(line, sizeof(line), "BMP280 T=%s%ld.%02ld C, P=%lu Pa\r\n",
							(temperature_c < 0) ? "-" : "",
							(long)(abs_t / 100),
							(long)(abs_t % 100),
							(unsigned long)pressure_pa);
					uart_send(line);
				}
				else uart_send("BMP280 read error\r\n");
			}
			else uart_send("BMP280 read error\r\n");
		}

		// KEYPAD EVENT ------------------------------------------------------------------------------------------------
		if(key_event)
		{
			key_event = 0;
			if(key_code != 0)
			{
				if (key_code == 13 || key_code == 14 || key_code == 15) save_event = 1;

				uart_send("Wcisnięty klawisz: ");
				char key_text[3];
				itoa(key_code, key_text, 10);
				uart_send(key_text);
				uart_send("\r\n");
			}
		}

		if(save_event)
		{
			save_event = 0;
            sd_res = f_open(&plik, "DANE.CSV", FA_WRITE | FA_OPEN_APPEND);
        	if (sd_res == FR_OK)
			{
            	dopisz_pomiar(temperature_c, pressure_pa);
				
            	f_close(&plik);
				uart_send("SD OK\r\n");
        	}
			else
			{
				uart_send("SD_FAIL\r\n");
				sd_state = 0;
			} 
		}
		// -------------------------------------------------------------------------------------------------------------
	}
}