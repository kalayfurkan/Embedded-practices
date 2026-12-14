#include "bmp280.h"
#include "spi.h"
#include "bsp.h"     // delay_ms

/* reg'den başlayarak len bayt okur. BMP280 adresi her baytta kendisi artırır. */
void bmp280_read(uint8_t reg, uint8_t *buf, uint32_t len){
	spi_cs_low();
	spi_transfer(reg | 0x80);              // Adres + okuma (bit 7 = 1). Gelen bayt çöp.
	for (uint32_t i = 0; i < len; i++) {
		buf[i] = spi_transfer(0x00);       // Boş bayt ver, karşılığında veri al
	}
	spi_cs_high();
}

/* reg'e tek bayt yazar. */
void bmp280_write(uint8_t reg, uint8_t val){
	spi_cs_low();
	spi_transfer(reg & 0x7F);              // Adres + yazma (bit 7 = 0)
	spi_transfer(val);                     // Veri
	spi_cs_high();
}

/* Kalibrasyon katsayıları (her çipte farklı, fabrikada yazılmış). 0x88'den itibaren, LSB önce. */
static uint16_t dig_T1, dig_P1;
static int16_t  dig_T2, dig_T3;
static int16_t  dig_P2, dig_P3, dig_P4, dig_P5, dig_P6, dig_P7, dig_P8, dig_P9;
static bool     ready = false;               // bmp280_init() başarılı oldu mu? Değilse okuma reddedilir.

/* c[i], c[i+1] -> 16 bit sayı. LSB önce! */
static uint16_t u16(const uint8_t *c, int i){ return (uint16_t)(c[i] | (c[i + 1] << 8)); }
static int16_t  s16(const uint8_t *c, int i){ return (int16_t)u16(c, i); }

bool bmp280_init(void){
	ready = false;
	uint8_t id;
	bmp280_read(0xD0, &id, 1);
	if (id != 0x58) {
		return false;                        // Sensör yok ya da kablo/SPI sorunu
	}

	uint8_t c[24];
	bmp280_read(0x88, c, 24);                // 0x88..0x9F: T1..T3, P1..P9 (her biri 2 bayt)
	dig_T1 = u16(c, 0);
	dig_T2 = s16(c, 2);
	dig_T3 = s16(c, 4);
	dig_P1 = u16(c, 6);
	dig_P2 = s16(c, 8);
	dig_P3 = s16(c, 10);
	dig_P4 = s16(c, 12);
	dig_P5 = s16(c, 14);
	dig_P6 = s16(c, 16);
	dig_P7 = s16(c, 18);
	dig_P8 = s16(c, 20);
	dig_P9 = s16(c, 22);

	bmp280_write(0xF4, 0x27);                // sıcaklık x1, basınç x1, normal (sürekli) mod
	delay_ms(10);                            // İlk ölçümün bitmesini bekle
	ready = true;
	return true;
}

/* Sıcaklık (°C) ve basınç (hPa). Aynı ölçümden, tek okumada. bmp280_init() başarısızsa false. */
bool bmp280_measure(float *celsius, float *hpa){
	if (!ready) {
		return false;                        // bmp280_init() çağrılmamış ya da başarısız olmuş
	}

	uint8_t d[6];
	bmp280_read(0xF7, d, 6);                 // basınç msb/lsb/xlsb, sıcaklık msb/lsb/xlsb
	uint32_t adc_P = ((uint32_t)d[0] << 12) | ((uint32_t)d[1] << 4) | ((uint32_t)d[2] >> 4);
	uint32_t adc_T = ((uint32_t)d[3] << 12) | ((uint32_t)d[4] << 4) | ((uint32_t)d[5] >> 4);

	/* Bosch'un formülleri, BMP280 datasheet appendix "floating point" versiyonu */

	/* Sıcaklık */
	float var1 = (adc_T / 16384.0f - dig_T1 / 1024.0f) * dig_T2;
	float var2 = (adc_T / 131072.0f - dig_T1 / 8192.0f);
	var2 = var2 * var2 * dig_T3;
	float t_fine = var1 + var2;              // Basınç formülü bunu kullanıyor
	*celsius = t_fine / 5120.0f;

	/* Basınç */
	var1 = t_fine / 2.0f - 64000.0f;
	var2 = var1 * var1 * dig_P6 / 32768.0f;
	var2 = var2 + var1 * dig_P5 * 2.0f;
	var2 = var2 / 4.0f + dig_P4 * 65536.0f;
	var1 = (dig_P3 * var1 * var1 / 524288.0f + dig_P2 * var1) / 524288.0f;
	var1 = (1.0f + var1 / 32768.0f) * dig_P1;
	if (var1 == 0.0f) {
		return false;                        // Sıfıra bölmeyi önle (datasheet'teki kontrol)
	}
	float p = 1048576.0f - adc_P;
	p = (p - var2 / 4096.0f) * 6250.0f / var1;
	var1 = dig_P9 * p * p / 2147483648.0f;
	var2 = p * dig_P8 / 32768.0f;
	p = p + (var1 + var2 + dig_P7) / 16.0f;  // Pa

	*hpa = p / 100.0f;                       // 100 Pa = 1 hPa
	return true;
}
