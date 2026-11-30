#include "ff.h"      // Musi być dołączony przed diskio.h (definiuje BYTE, UINT, LBA_t)
#include "diskio.h"
#include "sdcard.h"      // Deklaracje: sd_init(), sd_read_sector(), sd_write_sector()

static DSTATUS stan_dysku = STA_NOINIT;

// 1. Zwraca aktualny stan karty
DSTATUS disk_status(BYTE pdrv) {
    if (pdrv != 0) {
        return STA_NOINIT; // Obsługujemy tylko jeden dysk (nr 0)
    }
    return stan_dysku;
}

// 2. Inicjalizuje kartę SD (wywoływane automatycznie przez f_mount)
DSTATUS disk_initialize(BYTE pdrv) {
    if (pdrv != 0) {
        return STA_NOINIT;
    }

    if (sd_init()) {
        stan_dysku = 0; // 0 oznacza: karta gotowa
    } else {
        stan_dysku = STA_NOINIT;
    }
    return stan_dysku;
}

// 3. Odczyt jednego lub kilku kolejnych sektorów po 512 B
DRESULT disk_read(BYTE pdrv, BYTE *buff, LBA_t sector, UINT count) {
    if (pdrv != 0 || (stan_dysku & STA_NOINIT)) {
        return RES_NOTRDY;
    }

    for (UINT i = 0; i < count; i++) {
        if (!sd_read((uint32_t)sector, buff)) {
            return RES_ERROR;
        }
        sector++;
        buff += 512;
    }
    return RES_OK;
}

// 4. Zapis jednego lub kilku kolejnych sektorów po 512 B
DRESULT disk_write(BYTE pdrv, const BYTE *buff, LBA_t sector, UINT count) {
    if (pdrv != 0 || (stan_dysku & STA_NOINIT)) {
        return RES_NOTRDY;
    }

    for (UINT i = 0; i < count; i++) {
        if (!sd_write((uint32_t)sector, buff)) {
            return RES_ERROR;
        }
        sector++;
        buff += 512;
    }
    return RES_OK;
}

// 5. Polecenia kontrolne (przy zapisie wymagane jest tylko CTRL_SYNC)
DRESULT disk_ioctl(BYTE pdrv, BYTE cmd, void *buff) {
    (void)buff;
    if (pdrv != 0 || (stan_dysku & STA_NOINIT)) {
        return RES_NOTRDY;
    }

    if (cmd == CTRL_SYNC) {
        // Nasze sd_write_sector() już czeka na zakończenie zapisu Flash,
        // więc karta jest zawsze zsynchronizowana.
        return RES_OK;
    }
    return RES_PARERR;
}