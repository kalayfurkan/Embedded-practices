#ifndef BMP280_H
#define BMP280_H

#include <stdint.h>
#include <stdbool.h>

/* BMP280 basınç/sıcaklık sensörü, SPI1 üzerinden (CS = PB6). Önce spi_init() çağrılmalı. */

void bmp280_read(uint8_t reg, uint8_t *buf, uint32_t len);   // reg'den başlayarak len bayt oku
void bmp280_write(uint8_t reg, uint8_t val);                 // reg'e bir bayt yaz

/* Sensörü kurar: chip_id kontrolü, kalibrasyon okuma, ölçümü başlatma (~10 ms).
 * spi_init()'ten sonra, açılışta bir kere çağrılır. Sensör yoksa (chip_id != 0x58) false. */
bool bmp280_init(void);

/* Sıcaklık (°C, ör. 25.08) ve basınç (hPa, ör. 1006.53), aynı ölçümden.
 * bmp280_init() başarılı olmadıysa false döner. */
bool bmp280_measure(float *celsius, float *hpa);

#endif
