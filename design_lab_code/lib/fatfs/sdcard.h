#ifndef SDCARD_H
#define SDCARD_H

#include <avr/io.h>
#include <util/delay.h>

#define SD_CS    PC5
#define SD_MOSI  PB3
#define SD_MISO  PB4
#define SD_SCK   PB5

uint8_t sd_init(void);
uint8_t sd_read(uint32_t sector, uint8_t *buf);
uint8_t sd_write(uint32_t sector, const uint8_t *buf);

#endif