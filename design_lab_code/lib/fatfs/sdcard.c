#include "sdcard.h"


// =========================================================
// Podstawowa komunikacja SPI
// =========================================================

static void spi_init(void)
{
    /* Set MOSI and SCK output, MISO input */
    DDRB |= (1<<SD_MOSI)|(1<<SD_SCK);
    DDRB &= ~(1<<SD_MISO);
    DDRC |= (1<<SD_CS); // CS output
    PORTC |= (1<<SD_CS);
    PORTB &= ~(1<<SD_MISO);

    /* Enable SPI, Master, set clock rate fck/16 */
    SPSR0 &= ~(1 << SPI2X);
    SPCR0 = (1<<SPE)|(1<<MSTR)|(1<<SPR0)|(1<<SPR1);
}

static uint8_t spi_transmit(uint8_t Data)
{
    /* Start transmission */
    SPDR0 = Data;
    /* Wait for transmission complete */
    while(!(SPSR0 & (1<<SPIF))){;}
    return SPDR0;
}

// =========================================================
// Podstawowa obsługa SDHC
// =========================================================

static void sd_on(void)
{
    PORTC &= ~(1<<SD_CS);
    spi_transmit(0xFF);
}

static void sd_off(void)
{
    PORTC |= (1<<SD_CS);
    spi_transmit(0xFF);
}

// Wysyłanie komendy dla karty SD
static uint8_t sd_cmd(uint8_t cmd, uint32_t arg, uint8_t crc)
{
    // Każda komenda SD to: [0x40 | numer] + [4 bajty argumentu] + [CRC]
    spi_transmit(0x40 | cmd);
    spi_transmit((uint8_t)(arg >> 24));
    spi_transmit((uint8_t)(arg >> 16));
    spi_transmit((uint8_t)(arg >> 8));
    spi_transmit((uint8_t)(arg));
    spi_transmit(crc);

    // Karta odpowiada bajtem R1, który ma bit 7 równy 0 (maks. 8 prób)
    for (uint8_t i = 0; i < 8; i++)
    {
        uint8_t r1 = spi_transmit(0xFF);
        if ((r1 & 0x80) == 0) {
            return r1;
        }
    }
    return 0xFF; // timeout
}

// Inicjalizacja SD
uint8_t sd_init(void)
{
    uint8_t r1;
    uint8_t resp[4];

    spi_init();
    _delay_ms(50);

    // Wybudzenie karty - 80 taktów zegara przy CS w stanie wysokim
    PORTC |= (1 << SD_CS);
    for (uint8_t i = 0; i < 10; i++)
    {
        spi_transmit(0xFF);
    }

    // CMD0 - przełączenie karty w tryb SPI (oczekujemy R1 = 0x01)
    for (uint8_t attempt = 0; attempt < 5; attempt++)
    {
        sd_on();
        r1 = sd_cmd(0, 0, 0x95);
        sd_off();
        if (r1 == 0x01) {
            break;
        }
        _delay_ms(10);
    }
    if (r1 != 0x01) {
        return 0;
    }

    // CMD8 - sprawdzenie wersji karty (SD v2.0+ vs SD v1.x) i zakresu napięcia 2.7-3.6V
    sd_on();
    r1 = sd_cmd(8, 0x000001AAUL, 0x87);
    if (r1 == 0x01)
    {
        for (uint8_t i = 0; i < 4; i++)
        {
            resp[i] = spi_transmit(0xFF);
        }
        sd_off();
        if ((resp[2] & 0x0F) != 0x01 || resp[3] != 0xAA) {return 0;}
    }
    else {sd_off();}

    // Pętla CMD55 + ACMD41 - uruchomienie karty SDHC (oczekujemy R1 = 0x00)
    for (uint16_t i = 0; i < 200; i++)
    {
        sd_on();
        sd_cmd(55, 0, 0xFF);                    // Zapowiedź komendy rozszerzonej
        sd_off();

        sd_on();
        r1 = sd_cmd(41, 0x40000000UL, 0xFF);    // 0x40000000 = flaga obsługi SDHC
        sd_off();

        if (r1 == 0x00) {return 1;} // Udana inicjalizacja
        
        _delay_ms(10);
    }

    return 0; // Błąd inicjalizacji
}

uint8_t sd_read(uint32_t sector, uint8_t *buf) {
    sd_on();

    // Wyślij żądanie odczytu sektora (CMD17)
    if (sd_cmd(17, sector, 0xFF) != 0x00)
    {
        sd_off();
        return 0;
    }

    // Czekaj, aż karta wyśle znacznik początku danych: 0xFE
    uint8_t token = 0xFF;
    for (uint16_t i = 0; i < 50000; i++)
    {
        token = spi_transmit(0xFF);
        if (token != 0xFF)
        {
            break;
        }
    }
    if (token != 0xFE)
    {
        sd_off();
        return 0;
    }

    // Odbierz 512 bajtów sektora
    for (uint16_t i = 0; i < 512; i++)
    {
        buf[i] = spi_transmit(0xFF);
    }

    // Odbierz i pomiń 2 bajty sumy kontrolnej CRC16
    spi_transmit(0xFF);
    spi_transmit(0xFF);

    sd_off();
    return 1;
}

uint8_t sd_write(uint32_t sector, const uint8_t *buf) {
    sd_on();

    // Wyślij żądanie zapisu sektora (CMD24)
    if (sd_cmd(24, sector, 0xFF) != 0x00)
    {
        sd_off();
        return 0;
    }

    spi_transmit(0xFF); // 1 bajt przerwy
    spi_transmit(0xFE); // Znacznik początku wysyłanych danych

    // Wyślij 512 bajtów danych
    for (uint16_t i = 0; i < 512; i++)
    {
        spi_transmit(buf[i]);
    }

    // Wyślij 2 fikcyjne bajty CRC16
    spi_transmit(0xFF);
    spi_transmit(0xFF);

    // Sprawdź odpowiedź karty: końcówka 0x05 oznacza "dane przyjęte"
    if ((spi_transmit(0xFF) & 0x1F) != 0x05)
    {
        sd_off();
        return 0;
    }

    // Karta trzyma linię MISO w stanie niskim (0x00), dopóki zapisuje pamięć Flash.
    // Czekamy, aż zwróci 0xFF (gotowość).
    for (uint16_t i = 0; i < 50000; i++) {
        if (spi_transmit(0xFF) == 0xFF)
        {
            sd_off();
            return 1;
        }
        _delay_us(10);
    }

    sd_off();
    return 0;
}