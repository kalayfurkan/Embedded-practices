#ifndef I2C_H
#define I2C_H

#include <stdint.h>
#include <stdbool.h>

/* I2C1, controller (master), 100 kHz. SCL = PB8 (D15), SDA = PB9 (D14). */

void i2c_init(void);

/*
 * 7-bit adresli cihaza len bayt yazar: START, adres+W, veri..., STOP.
 * Dönüş: true = hepsi gitti, false = cevap yok (NACK) ya da zaman aşımı.
 * Örnek: uint8_t ptr = 0x00; i2c_write(0x68, &ptr, 1);   // DS1307 göstergesini 0'a koy
 * Gereken: systick_init() (zaman aşımı ms_ticks ile sayılır)
 */
bool i2c_write(uint8_t addr, const uint8_t *data, uint32_t len);

/*
 * 7-bit adresli cihazdan len bayt okur: START, adres+R, veri (ACK ... son bayt NACK), STOP.
 * Dönüş: true = hepsi okundu, false = cevap yok (NACK) ya da zaman aşımı.
 * Örnek: uint8_t t[7]; i2c_read(0x68, t, 7);   // DS1307'den göstergenin olduğu yerden 7 kutu
 */
bool i2c_read(uint8_t addr, uint8_t *buf, uint32_t len);

/*
 * Teşhis: tellerin şu anki seviyesi.
 * bit0 = SCL, bit1 = SDA (1 = yüksek), bit2 = BUSY.
 * Boştaki sağlam hat: SCL=1, SDA=1, BUSY=0.
 */
uint32_t i2c_lines(void);

#endif
