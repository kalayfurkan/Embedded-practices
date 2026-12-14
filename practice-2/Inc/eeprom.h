#ifndef EEPROM_H
#define EEPROM_H

#include <stdint.h>
#include <stdbool.h>

/* 24C32 I2C EEPROM (DS1307 modülünün üstünde), adres 0x50, 4096 bayt (0x000-0xFFF).
 * Önce i2c_init() ve systick_init() çağrılmalı. */

#define EEPROM_SIZE 4096u

/* addr'den başlayarak len bayt yazar. Sayfa sınırlarını kendisi böler, her sayfadan sonra
 * yazmanın bitmesini bekler. Hata (cevap yok, sınır dışı) olursa false. */
bool eeprom_write(uint16_t addr, const uint8_t *data, uint32_t len);

/* addr'den başlayarak len bayt okur. Hata olursa false. */
bool eeprom_read(uint16_t addr, uint8_t *buf, uint32_t len);

#endif
