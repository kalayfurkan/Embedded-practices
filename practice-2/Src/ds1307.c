#include "ds1307.h"
#include "i2c.h"

#define DS1307_ADDR  0x68u

/* Kutular (DS1307 datasheet, "Timekeeper Registers"):
 *   0x00 saniye  bit7 = CH (1: saat durmuş), bit6:0 = saniye (BCD)
 *   0x01 dakika  bit6:0 = dakika (BCD)
 *   0x02 saat    bit6 = 12/24 modu (0: 24 saat), bit5:0 = saat (BCD) */

static uint8_t bcd_to_dec(uint8_t bcd)        // 0x37 -> 37
{
    return (uint8_t)((bcd >> 4) * 10u + (bcd & 0x0Fu));
}

static uint8_t dec_to_bcd(uint8_t dec)        // 37 -> 0x37
{
    return (uint8_t)(((dec / 10u) << 4) | (dec % 10u));
}

bool ds1307_get_time(uint8_t *saat, uint8_t *dakika, uint8_t *saniye)
{
    uint8_t ptr = 0x00;
    uint8_t t[3];

    if (!i2c_write(DS1307_ADDR, &ptr, 1)) return false;   // Göstergeyi 0'a koy
    if (!i2c_read (DS1307_ADDR, t, 3))    return false;   // Saniye, dakika, saat

    *saniye = bcd_to_dec(t[0] & 0x7Fu);                    // CH bitini at
    *dakika = bcd_to_dec(t[1] & 0x7Fu);
    *saat   = bcd_to_dec(t[2] & 0x3Fu);                    // 12/24 bitini at
    return true;
}

bool ds1307_set_time(uint8_t saat, uint8_t dakika, uint8_t saniye)
{
    if (saat > 23u || dakika > 59u || saniye > 59u) {
        return false;
    }

    /* İlk bayt göstergeyi 0'a koyar, sonrakiler sırayla 0x00, 0x01, 0x02 kutularına yazılır. */
    uint8_t buf[4];
    buf[0] = 0x00;
    buf[1] = dec_to_bcd(saniye);                            // bit7 (CH) = 0 -> saat çalışsın
    buf[2] = dec_to_bcd(dakika);
    buf[3] = dec_to_bcd(saat);                              // bit6 = 0 -> 24 saat modu

    return i2c_write(DS1307_ADDR, buf, 4);
}
