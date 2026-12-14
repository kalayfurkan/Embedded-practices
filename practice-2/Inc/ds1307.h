#ifndef DS1307_H
#define DS1307_H

#include <stdint.h>
#include <stdbool.h>

/* DS1307 saat çipi, I2C adresi 0x68. Önce i2c_init() çağrılmalı. 24 saat modu. */

bool ds1307_get_time(uint8_t *saat, uint8_t *dakika, uint8_t *saniye);
bool ds1307_set_time(uint8_t saat, uint8_t dakika, uint8_t saniye);   // Saati de başlatır (CH = 0)

#endif
