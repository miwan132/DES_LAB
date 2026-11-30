#include <stdint.h>
#include <stdlib.h>
#include <avr/io.h>
#include <avr/interrupt.h>
#include <util/atomic.h>
#include <stdio.h>

#include "bmp280.h"
#include "twi1.h"
#include "uart.h"
#include "keypad.h"
#include "display.h"
#include "fatfs/sdcard.h"
#include "fatfs/ff.h"

static volatile uint8_t display_tens = 0; // zmienna do wyświetlania dziesiątek temperatury na wyświetlaczu 7-seg
static volatile uint8_t display_ones = 0; // zmienna do wyświetlania jedności temperatury na wyświetlaczu 7-seg
static volatile uint8_t sensor_event = 0;  // flaga od sensora dla main
static volatile uint8_t key_event = 0;  // flaga od klawiatury dla main
static volatile uint8_t key_code = 0;   // kod naciśniętego klawisza
static uint8_t key_candidate = 0; // kandydat na kod naciśniętego klawisza
static uint8_t debounce_count = 0; // licznik przerwań dla debouncingu klawiatury
static volatile uint8_t key_cooldown = 0; // flaga blokady klawiatury po naciśnięciu klawisza 

static FATFS fs;
static FIL plik;

static void dopisz_pomiar(int32_t temp, uint32_t cisnienie)
{
	static uint32_t nr = 0;
	nr++;
    char linia[32];
    UINT zapisano;
    int32_t abs_t = labs(temp);
    const char *znak = (temp < 0) ? "-" : "";

    int dl = snprintf(linia, sizeof(linia), "%lu;%s%ld.%02ld;%lu\r\n", nr, znak, abs_t / 100, abs_t % 100, cisnienie);
    f_write(&plik, linia, (UINT)dl, &zapisano);
}


void system_timer_init(void)
{
	TCCR2A = (1 << WGM21);  /* CTC */
    TCCR2B = 0;
    TCNT2 = 0;
    OCR2A = 249;            /* 1 kHz przy F_CPU=16 MHz, preskalerze 64 */
    TIFR2 = (1 << OCF2A);
    TIMSK2 = (1 << OCIE2A);
    TCCR2B = (1 << CS22);   /* preskaler 64 */
}


ISR(TIMER2_COMPA_vect)
{
	static uint8_t digit = 0;
	static uint16_t ktimer = 0;
	static uint16_t stimer = 0;
	static uint16_t key_cooldown_counter = 0;

	// przerwanie wyświetlacza 1 kHz
    if (digit == 0)
    {
		set_digit(display_tens, 1);
		digit = 1;}
    else
    {
		set_digit(display_ones, 2);
		digit = 0;}

	// przerwanie sensora co 1 s
	if (++stimer >= 1000 && sensor_event == 0)
	{
		sensor_event = 1;
		stimer = 0;
	}

	// przerwanie klawiatury co 10 ms
	if (++ktimer >= 10)
	{
		ktimer = 0;
		uint8_t test;
		test = keypad_position();

		if (test != 0 && key_cooldown == 0)
		{
			if(key_candidate == test && debounce_count < 6) debounce_count++;
			else if(key_candidate != test)
			{
				key_candidate = test;
				debounce_count = 0;
			}
			else
			{
				key_code = key_candidate;
				key_event = 1;
				key_cooldown = 1; // ustawienie flagi blokady klawiatury po naciśnięciu klawisza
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

int main(void)
{
	int32_t temperature_c = 0;
	uint32_t pressure_pa = 0;
	int8_t bmp280_status = bmp280_port_init();

	uart_init();
	keypad_init();
	display_init();

	if (bmp280_status == BMP280_OK)
	{
		uart_send("BMP280 OK\r\n");
	}
	else
	{
		uart_send("BMP280 init error: ");

		char error_text[6];
		itoa(bmp280_status, error_text, 10);
		uart_send(error_text);
		uart_send("\r\n");
	}

	// 1. Zamontuj kartę (parametr 1 = natychmiastowe uruchomienie disk_initialize) -----------------------------------
    FRESULT sd_res = f_mount(&fs, "", 1);
    if (sd_res == FR_OK) 
	{

        // 2. Otwórz lub utwórz plik DANE.CSV w trybie dopisywania
        sd_res = f_open(&plik, "DANE.CSV", FA_WRITE | FA_OPEN_APPEND);
        if (sd_res == FR_OK)
		{

            // Jeśli plik jest pusty (nowy), dopisz nagłówek kolumn dla Excela
            if (f_size(&plik) == 0) {
                UINT bw;
                f_write(&plik, "Nr;Temp_C;Cisnienie_hPa\r\n", 25, &bw);
            }

            // // 3. Zapisz przykładowe pomiary
            // for (uint32_t i = 1; i <= 10; i++) {
            //     dopisz_pomiar(i, 235, 1013);
            //     _delay_ms(500);
            // }

            // 4. OBOWIĄZKOWE: zamknij plik, aby zapisać jego nowy rozmiar w FAT32
            f_close(&plik);
			uart_send("SD OK\r\n");
        }
		else
		{
			uart_send("SD FAILED\r\n");
		}

        // 5. Odmontuj kartę
        //f_mount(NULL, "", 0);
    }
	else
	{
		uart_send("SD FAILED\r\n");
	}
	//---------------------------------------------------------------------------------------------------------------

	system_timer_init();
	sei();

	// =========================================================
	// KONIEC SETUPU, POCZĄTEK GŁÓWNEJ PĘTLI PROGRAMU
	// =========================================================

	while (1)
	{
		if(key_event)
		{
			key_event = 0;

			if(key_code != 0)
			{
				uart_send("Wcisnięty klawisz: ");
				char key_text[3];
				itoa(key_code, key_text, 10);
				uart_send(key_text);
				uart_send("\r\n");

				if(key_code == 13 || key_code == 14 || key_code == 15)
				{
                	sd_res = f_open(&plik, "DANE.CSV", FA_WRITE | FA_OPEN_APPEND);
        			if (sd_res == FR_OK)
					{
            			dopisz_pomiar(temperature_c, pressure_pa);

            			// 4. OBOWIĄZKOWE: zamknij plik, aby zapisać jego nowy rozmiar w FAT32
            			f_close(&plik);
						uart_send("SD OK\r\n");
        			}
				}
			}
		}

		if (bmp280_status == BMP280_OK && sensor_event)
		{
			sensor_event = 0;
			uint8_t bmp280_read_status = bmp280_port_read(&temperature_c, &pressure_pa);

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
			else
			{
				uart_send("BMP280 read error\r\n");
			}
		}


	}
}