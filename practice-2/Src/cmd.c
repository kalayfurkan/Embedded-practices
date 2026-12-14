#include "cmd.h"
#include "uart.h"
#include "bsp.h"
#include "buzzer.h"
#include "ds1307.h"
#include "bmp280.h"
#include "alarm.h"
#include "eeprom.h"
#include "i2c.h"
#include <string.h>     // strcmp

/*
 * Kuyruktaki karakterleri line[]'a biriktirir. Enter gelince satırı bitirip true döner.
 * main bunu her turda çağırır; kuyrukta karakter yoksa hemen false döner (beklemez).
 */
bool cmd_read_line(char *line, uint32_t max)
{
    static uint32_t len = 0;    // Kaç karakter biriktirdik? static: çağrılar arasında değerini korur
    char c;

    while (uart_getc(&c)) {                         // Kuyrukta ne varsa işle, boşsa döngüden çık

        if (c == '\r' || c == '\n') {               // Enter (PuTTY '\r', bazı terminaller '\n' ya da "\r\n" gönderir)
            if (len == 0) {
                continue;                           // Boş satır ya da "\r\n"nin ikinci yarısı: yok say
            }
            line[len] = '\0';                       // String'i bitir
            len = 0;                                // Sonraki satır baştan başlasın
            uart_puts("\r\n");                      // Ekranda alt satıra geç
            return true;                            // Satır hazır
        }

        if (c == 0x08 || c == 0x7F) {               // Backspace (terminale göre 0x08 ya da 0x7F)
            if (len > 0) {
                len--;
                uart_puts("\b \b");                 // Geri git, boşlukla sil, tekrar geri git
            }
            continue;
        }

        if (len < max - 1u) {                       // Son yer '\0' için ayrılmış
            line[len] = c;
            len++;
            uart_putc(c);                           // Echo: yazılanı ekranda göster
        }                                           // Dizi doluysa karakter yok sayılır
    }

    return false;                                   // Enter henüz gelmedi
}

/*
 * Tamamlanmış satırı bilinen komutlarla karşılaştırıp işler.
 * strcmp(a, b) iki string AYNIYSA 0 döner.
 */
static uint32_t buzzer_volume = 1u;     // Son ayarlanan ses (binde). 1 = en kısık

/* "123" gibi bir metni sayıya çevirir. Rakam dışı bir şey ya da boş metin varsa false döner. */
static bool parse_u32(const char *s, uint32_t *out)
{
    uint32_t v = 0;
    if (*s == '\0') {
        return false;
    }
    while (*s != '\0') {
        if (*s < '0' || *s > '9') {
            return false;
        }
        v = v * 10u + (uint32_t)(*s - '0');
        if (v > 100000u) {                  // Saçma büyük sayı: taşmadan önce dur
            return false;
        }
        s++;
    }
    *out = v;
    return true;
}

/* 7 -> "07": saat gösteriminde hep iki hane */
static void put_2digit(uint8_t n)
{
    uart_putc((char)('0' + n / 10u));
    uart_putc((char)('0' + n % 10u));
}

/* uart'ımız float yazamıyor: 25.08 -> 2508 yapıp tam ve ondalık kısmı ayrı yaz */
static void put_float2(float x)
{
    int32_t c = (int32_t)(x * 100.0f + (x >= 0.0f ? 0.5f : -0.5f));
    if (c < 0) {
        uart_putc('-');
        c = -c;
    }
    uart_put_u32((uint32_t)c / 100u);       // Tam kısım
    uart_putc('.');
    put_2digit((uint8_t)(c % 100));         // Ondalık, hep iki hane
}

/* "14:30:00" -> 14, 30, 0. Biçim tam olarak SS:DD:ss olmalı. */
static bool parse_time(const char *s, uint8_t *h, uint8_t *m, uint8_t *sec)
{
    if (strlen(s) != 8u || s[2] != ':' || s[5] != ':') {
        return false;
    }
    const uint8_t pos[6] = {0, 1, 3, 4, 6, 7};      // Rakamların olduğu yerler
    for (uint32_t i = 0; i < 6u; i++) {
        if (s[pos[i]] < '0' || s[pos[i]] > '9') {
            return false;
        }
    }
    *h   = (uint8_t)((s[0] - '0') * 10 + (s[1] - '0'));
    *m   = (uint8_t)((s[3] - '0') * 10 + (s[4] - '0'));
    *sec = (uint8_t)((s[6] - '0') * 10 + (s[7] - '0'));
    return true;
}

/* "07:30" -> 7, 30. Sonuna ":00" ekleyip parse_time'ı kullanır. */
static bool parse_hm(const char *s, uint8_t *h, uint8_t *m)
{
    if (strlen(s) != 5u) {
        return false;
    }
    char buf[9];
    memcpy(buf, s, 5);
    memcpy(buf + 5, ":00", 4);                       // '\0' dahil
    uint8_t sec;
    return parse_time(buf, h, m, &sec) && *h <= 23u && *m <= 59u;
}

/* "100 42" -> 100, 42. İki sayı, arada tek boşluk. */
static bool parse_two(const char *s, uint32_t *a, uint32_t *b)
{
    char buf[16];
    if (strlen(s) >= sizeof(buf)) {
        return false;
    }
    strcpy(buf, s);
    char *sp = strchr(buf, ' ');
    if (sp == 0) {
        return false;
    }
    *sp = '\0';                                      // İki parçaya böl
    return parse_u32(buf, a) && parse_u32(sp + 1, b);
}

/* 0xA5 -> "A5" */
static void put_hex8(uint8_t x)
{
    const char *hex = "0123456789ABCDEF";
    uart_putc(hex[x >> 4]);
    uart_putc(hex[x & 0x0Fu]);
}

void cmd_handle(const char *line)
{
    if (strcmp(line, "LED ON") == 0) {
        turn_on_led();
        uart_puts("LED yandi\r\n");

    } else if (strcmp(line, "LED OFF") == 0) {
        turn_off_led();
        uart_puts("LED sondu\r\n");

    } else if (strcmp(line, "TICK") == 0) {
        uart_puts("ms_ticks = ");
        uart_put_u32(ms_ticks);
        uart_puts("\r\n");

    } else if (strcmp(line, "BUZ ON") == 0) {
        buzzer_on(440u, buzzer_volume);              // La notası, son ayarlanan seste (başta binde 1 ~2 µs)
        uart_puts("Buzzer 440 Hz, ses = ");
        uart_put_u32(buzzer_volume);
        uart_puts("\r\n");

    } else if (strcmp(line, "BUZ OFF") == 0) {
        buzzer_off();
        uart_puts("Buzzer sustu\r\n");

    } else if (strncmp(line, "VOL ", 4) == 0) {      // "VOL 4" gibi: sesi kartı yeniden yüklemeden ayarla
        uint32_t v;
        if (parse_u32(line + 4, &v) && v >= 1u && v <= 500u) {
            buzzer_volume = v;
            buzzer_on(440u, buzzer_volume);
            uart_puts("Ses = ");
            uart_put_u32(buzzer_volume);
            uart_puts("\r\n");
        } else {
            uart_puts("Kullanim: VOL 1..500\r\n");
        }

    } else if (strcmp(line, "TIME") == 0) {
        uint8_t h, m, s;
        if (ds1307_get_time(&h, &m, &s)) {
            put_2digit(h); uart_putc(':');
            put_2digit(m); uart_putc(':');
            put_2digit(s); uart_puts("\r\n");
        } else {
            uart_puts("DS1307 cevap vermiyor (kablo / lehim?)\r\n");
        }

    } else if (strcmp(line, "I2C") == 0) {           // Teşhis: tellerin seviyesi + adres taraması
        uint32_t l = i2c_lines();
        uart_puts("SCL="); uart_putc((l & 1u) ? '1' : '0');
        uart_puts(" SDA="); uart_putc((l & 2u) ? '1' : '0');
        uart_puts(" BUSY="); uart_putc((l & 4u) ? '1' : '0');
        uart_puts("\r\nTarama:");
        uint32_t found = 0;
        for (uint8_t a = 0x08; a <= 0x77; a++) {
            if (i2c_write(a, 0, 0)) {                // 0 baytlık yazma: "orada kimse var mı?"
                uart_puts(" 0x"); put_hex8(a);
                found++;
            }
        }
        uart_puts(found ? "\r\n" : " hicbir cihaz cevap vermedi\r\n");

    } else if (strncmp(line, "EEW ", 4) == 0) {      // "EEW 100 42": 100. adrese 42 yaz
        uint32_t addr, val;
        if (!parse_two(line + 4, &addr, &val) || addr >= EEPROM_SIZE || val > 255u) {
            uart_puts("Kullanim: EEW adres deger  (adres 0..4095, deger 0..255)\r\n");
        } else {
            uint8_t v = (uint8_t)val;
            uart_puts(eeprom_write((uint16_t)addr, &v, 1) ? "Yazildi\r\n"
                                                          : "EEPROM cevap vermiyor\r\n");
        }

    } else if (strncmp(line, "EER ", 4) == 0) {      // "EER 100 8": 100. adresten 8 bayt oku
        uint32_t addr, n;
        if (!parse_two(line + 4, &addr, &n) || n == 0u || n > 64u || addr + n > EEPROM_SIZE) {
            uart_puts("Kullanim: EER adres adet  (adet 1..64)\r\n");
        } else {
            uint8_t buf[64];
            if (eeprom_read((uint16_t)addr, buf, n)) {
                for (uint32_t i = 0; i < n; i++) {
                    put_hex8(buf[i]);
                    uart_putc(' ');
                }
                uart_puts("\r\n");
            } else {
                uart_puts("EEPROM cevap vermiyor\r\n");
            }
        }

    } else if (strcmp(line, "ALARM OFF") == 0) {
        alarm_off();
        uart_puts("Alarm kapatildi\r\n");

    } else if (strncmp(line, "ALARM ", 6) == 0) {    // "ALARM 07:30"
        uint8_t h, m;
        if (parse_hm(line + 6, &h, &m)) {
            alarm_set(h, m);
            uart_puts("Alarm kuruldu: ");
            put_2digit(h); uart_putc(':'); put_2digit(m);
            uart_puts("\r\n");
        } else {
            uart_puts("Kullanim: ALARM SS:DD  (ornek ALARM 07:30)  ya da  ALARM OFF\r\n");
        }

    } else if (strncmp(line, "SET ", 4) == 0) {      // "SET 14:30:00"
        uint8_t h, m, s;
        if (!parse_time(line + 4, &h, &m, &s)) {
            uart_puts("Kullanim: SET SS:DD:ss  (ornek SET 14:30:00)\r\n");
        } else if (ds1307_set_time(h, m, s)) {
            uart_puts("Saat ayarlandi\r\n");
        } else {
            uart_puts("Ayarlanamadi (gecersiz saat ya da DS1307 cevap vermiyor)\r\n");
        }

    } else if (strcmp(line, "TEMP") == 0) {
        float t, p;
        if (bmp280_measure(&t, &p)) {
            put_float2(t);
            uart_puts(" C   ");
            put_float2(p);
            uart_puts(" hPa\r\n");
        } else {
            uart_puts("BMP280 hazir degil (acilista bulunamadi)\r\n");
        }

    } else if (strcmp(line, "HELP") == 0) {
        uart_puts("Komutlar:\r\n");
        uart_puts("  LED ON   - LED'i yak\r\n");
        uart_puts("  LED OFF  - LED'i sondur\r\n");
        uart_puts("  BUZ ON   - Buzzer 440 Hz (son ayarlanan seste)\r\n");
        uart_puts("  VOL n    - Buzzer sesi, n = 1..500 (binde)\r\n");
        uart_puts("  BUZ OFF  - Buzzer sustur\r\n");
        uart_puts("  TIME     - DS1307'den saati oku\r\n");
        uart_puts("  SET SS:DD:ss - Saati ayarla (ornek SET 14:30:00)\r\n");
        uart_puts("  ALARM SS:DD  - Alarm kur (ornek ALARM 07:30)\r\n");
        uart_puts("  ALARM OFF    - Alarmi kapat\r\n");
        uart_puts("  EEW a d  - EEPROM a adresine d yaz (ornek EEW 100 42)\r\n");
        uart_puts("  EER a n  - EEPROM a adresinden n bayt oku (ornek EER 100 8)\r\n");
        uart_puts("  TEMP     - BMP280 sicaklik ve basinc\r\n");
        uart_puts("  I2C      - I2C hatti teshisi + adres taramasi\r\n");
        uart_puts("  TICK     - Acilistan beri gecen ms\r\n");
        uart_puts("  HELP     - Bu liste\r\n");

    } else {
        uart_puts("Bilinmeyen komut: ");
        uart_puts(line);
        uart_puts("  (HELP yazin)\r\n");
    }
}
