#include "eeprom.h"
#include "i2c.h"
#include "bsp.h"        // ms_ticks
#include <string.h>     // memcpy

#define EEPROM_ADDR      0x50u   // 1010 + A2 A1 A0 (modülde 000)          datasheet 3.6, s.5
#define EEPROM_PAGE      32u     // Microchip 24C32: 64, Atmel AT24C32: 32 -> 32 ikisinde de güvenli
#define WRITE_TIMEOUT_MS 20u     // Yazma süresi Microchip: 5 ms, Atmel: 10 ms -> payıyla 20

/* Yazma sırasında EEPROM adresine ACK vermez. ACK verene kadar sor (ACK polling).
 * datasheet 5.0, s.7. i2c_write'ı 0 baytla çağırmak = sadece START, adres, STOP. */
static bool wait_ready(void)
{
    uint32_t start = ms_ticks;
    while (!i2c_write(EEPROM_ADDR, 0, 0)) {
        if (ms_ticks - start > WRITE_TIMEOUT_MS) {
            return false;                           // Hiç cevap vermedi: modül yok ya da bozuk
        }
    }
    return true;
}

bool eeprom_write(uint16_t addr, const uint8_t *data, uint32_t len)
{
    if ((uint32_t)addr + len > EEPROM_SIZE) {
        return false;
    }

    while (len > 0u) {
        /* Bu sayfada kaç bayt yer kaldı? Sayfa sınırını aşarsak EEPROM sayfanın başına sarar
         * ve eski veriyi bozar (datasheet 4.3, s.6). O yüzden en fazla sayfa sonuna kadar yaz. */
        uint32_t room = EEPROM_PAGE - (addr % EEPROM_PAGE);
        uint32_t n = (len < room) ? len : room;

        uint8_t buf[2 + EEPROM_PAGE];
        buf[0] = (uint8_t)(addr >> 8);              // Adres üst bayt (sadece alt 4 bit kullanılır)
        buf[1] = (uint8_t)(addr & 0xFFu);           // Adres alt bayt
        memcpy(&buf[2], data, n);

        if (!i2c_write(EEPROM_ADDR, buf, 2u + n)) {
            return false;
        }
        if (!wait_ready()) {                        // STOP'tan sonra EEPROM içeride yazıyor
            return false;
        }

        addr += (uint16_t)n;
        data += n;
        len  -= n;
    }
    return true;
}

bool eeprom_read(uint16_t addr, uint8_t *buf, uint32_t len)
{
    if ((uint32_t)addr + len > EEPROM_SIZE) {
        return false;
    }

    /* Random/sequential read (datasheet 6.2, 6.4): önce adresi yaz, sonra oku.
     * DS1307'deki "göstergeyi koy, sonra oku" ile aynı; sadece adres 2 bayt. */
    uint8_t a[2] = { (uint8_t)(addr >> 8), (uint8_t)(addr & 0xFFu) };
    if (!i2c_write(EEPROM_ADDR, a, 2)) {
        return false;
    }
    return i2c_read(EEPROM_ADDR, buf, len);
}
