#include "i2c.h"
#include "bsp.h"                                            // ms_ticks (zaman aşımı için)

#define RCC_AHB1ENR   (*(volatile uint32_t *)0x40023830)  // GPIOBEN = bit1    RM 6.3.10, s.142
#define RCC_APB1ENR   (*(volatile uint32_t *)0x40023840)  // I2C1EN  = bit21   RM 6.3.13, s.146

#define GPIOB_MODER   (*(volatile uint32_t *)0x40020400)  //                   RM 7.4.1,  s.185
#define GPIOB_OTYPER  (*(volatile uint32_t *)0x40020404)  // 1 = open-drain    RM 7.4.2,  s.185
#define GPIOB_AFRH    (*(volatile uint32_t *)0x40020424)  // pin 8..15         RM 7.4.10, s.189
#define GPIOB_IDR     (*(volatile uint32_t *)0x40020410)  // pinin gerçek seviyesi RM 7.4.5

#define I2C1_CR1      (*(volatile uint32_t *)0x40005400)  // PE = bit0         RM 24.6.1, s.762
#define I2C1_CR2      (*(volatile uint32_t *)0x40005404)  // FREQ = bit5:0     RM 24.6.2, s.764
#define I2C1_CCR      (*(volatile uint32_t *)0x4000541C)  // CCR = bit11:0     RM 24.6.8, s.770
#define I2C1_TRISE    (*(volatile uint32_t *)0x40005420)  // TRISE = bit5:0    RM 24.6.9, s.771
#define I2C1_DR       (*(volatile uint32_t *)0x40005410)  //                   RM 24.6.5, s.766
#define I2C1_SR1      (*(volatile uint32_t *)0x40005414)  // bayraklar         RM 24.6.6, s.766
#define I2C1_SR2      (*(volatile uint32_t *)0x40005418)  // BUSY = bit1       RM 24.6.7, s.769

#define CR1_START     (1u << 8)
#define CR1_STOP      (1u << 9)
#define CR1_SWRST     (1u << 15)                          // 1 = birimi resetle
#define CR1_ACK       (1u << 10)                          // 1 = her bayttan sonra "hı hı" (ACK) de
#define SR1_SB        (1u << 0)                           // START gitti
#define SR1_ADDR      (1u << 1)                           // Adres gitti, karşı taraf ACK verdi
#define SR1_BTF       (1u << 2)                           // Son bayt tamamen gitti
#define SR1_RXNE      (1u << 6)                           // DR'ye bayt geldi, okunabilir
#define SR1_TXE       (1u << 7)                           // DR boş, yeni bayt yazılabilir
#define SR1_AF        (1u << 10)                          // NACK geldi (karşıda kimse yok / cevap vermedi)
#define SR2_BUSY      (1u << 1)                           // Hatta biri konuşuyor

#define I2C_TIMEOUT_MS 10u

/* Birimi sıfırla ve hız ayarlarını yeniden yaz. SWRST bu register'ları da sildiği için ikisi bir arada. */
static void i2c_config(void)
{
    I2C1_CR1   |=  CR1_SWRST;                 // Birimi resetle: takılı kalan BUSY de silinir
    I2C1_CR1   &= ~CR1_SWRST;

    I2C1_CR2    = 16u;                        // Giriş saati 16 MHz
    I2C1_CCR    = 80u;                        // Standart mod, 80 x 62,5 ns = 5 us yüksek + 5 us alçak -> 100 kHz
    I2C1_TRISE  = 17u;                        // 1000 ns / 62,5 ns + 1
    I2C1_CR1   |= (1u << 0);                  // PE = 1
}

void i2c_init(void)
{
    /* 1) Saatler */
    RCC_AHB1ENR |= (1u << 1);                 // GPIOB
    RCC_APB1ENR |= (1u << 21);                // I2C1
    (void)RCC_APB1ENR;

    /* 2) Önce open-drain, SONRA AF: pin bir an bile push-pull olarak hatta karışmasın */
    GPIOB_OTYPER |= (1u << 8) | (1u << 9);

    /* 3) PB8, PB9 -> AF4 (I2C1_SCL, I2C1_SDA), DS Table 11 */
    GPIOB_AFRH  &= ~((0xFu << 0) | (0xFu << 4));
    GPIOB_AFRH  |=  ((0x4u << 0) | (0x4u << 4));
    GPIOB_MODER &= ~((3u << 16) | (3u << 18));
    GPIOB_MODER |=  ((2u << 16) | (2u << 18));

    /* 4) Pin geçişindeki parazit BUSY'yi takılı bırakabiliyor (errata). Resetle + ayarla + aç. */
    i2c_config();
}

/* Hat boşalana kadar bekler. Teller ikisi de 1 ama BUSY hâlâ 1 ise bayrak takılmıştır: birimi resetle. */
static bool wait_idle(void)
{
    uint32_t start = ms_ticks;
    while (I2C1_SR2 & SR2_BUSY) {
        if (ms_ticks - start > I2C_TIMEOUT_MS) {
            if ((GPIOB_IDR & ((1u << 8) | (1u << 9))) == ((1u << 8) | (1u << 9))) {
                i2c_config();                 // Teller boş, bayrak yalan söylüyor
                return (I2C1_SR2 & SR2_BUSY) == 0u;
            }
            return false;                     // Biri teli gerçekten aşağıda tutuyor
        }
    }
    return true;
}

/* SR1'deki bayrağı bekler. NACK gelirse ya da 10 ms geçerse false döner (sonsuza kadar donmasın). */
static bool wait_flag(uint32_t flag)
{
    uint32_t start = ms_ticks;
    while ((I2C1_SR1 & flag) == 0u) {
        if (I2C1_SR1 & SR1_AF) {
            return false;                     // Karşı taraf "duymadım" dedi
        }
        if (ms_ticks - start > I2C_TIMEOUT_MS) {
            return false;                     // Hiç cevap yok (kablo yok, pull-up yok...)
        }
    }
    return true;
}

/* Bir şey ters gidince: NACK bayrağını sil, STOP gönder, hattı bırak. */
static bool fail(void)
{
    I2C1_SR1 &= ~SR1_AF;                      // AF'ye 0 yazarak silinir
    I2C1_CR1 |= CR1_STOP;
    return false;
}

bool i2c_write(uint8_t addr, const uint8_t *data, uint32_t len)
{
    /* 0) Hat boş mu? */
    if (!wait_idle()) return false;

    /* 1) Numarayı çevir: START gönder, gitmesini bekle */
    I2C1_CR1 |= CR1_START;
    if (!wait_flag(SR1_SB)) return fail();

    /* 2) "0x68, sana yazacağım": adres + W (son bit 0), "buradayım" (ACK) bekle */
    I2C1_DR = (uint8_t)(addr << 1);           // Bu yazma SB'yi de siler
    if (!wait_flag(SR1_ADDR)) return fail();
    (void)I2C1_SR2;                           // ADDR böyle silinir: SR1 oku + SR2 oku. Bu satır olmazsa burada takılır.

    /* 3) Veriyi gönder: her bayttan önce DR'nin boşalmasını bekle (uart_putc'nin aynısı) */
    for (uint32_t i = 0; i < len; i++) {
        if (!wait_flag(SR1_TXE)) return fail();
        I2C1_DR = data[i];
    }
    if (len > 0u) {
        if (!wait_flag(SR1_BTF)) return fail();   // Son bayt tamamen gidip ACK alana kadar bekle
    }

    /* 4) Telefonu kapat */
    I2C1_CR1 |= CR1_STOP;
    return true;
}

bool i2c_read(uint8_t addr, uint8_t *buf, uint32_t len)
{
    if (len == 0u) {
        return true;                          // Okunacak bir şey yok
    }

    /* 0) Hat boş mu? */
    if (!wait_idle()) return false;

    /* Bu sefer "hı hı" diyen biziz: her gelen bayttan sonra ACK gönder */
    I2C1_CR1 |= CR1_ACK;

    /* 1) Numarayı çevir */
    I2C1_CR1 |= CR1_START;
    if (!wait_flag(SR1_SB)) return fail();

    /* 2) "0x68, senden OKUYACAĞIM": adres + R (son bit 1), "buradayım" bekle */
    I2C1_DR = (uint8_t)((addr << 1) | 1u);
    if (!wait_flag(SR1_ADDR)) return fail();

    /* Özel durum: tek bayt. "Sondan bir önceki" bayt yok, "yeter" kararını şimdi ver. */
    if (len == 1u) {
        I2C1_CR1 &= ~CR1_ACK;                 // Gelecek tek bayta "yeter" (NACK) de
        (void)I2C1_SR2;                       // ADDR'i sil -> bayt gelmeye başlar
        I2C1_CR1 |= CR1_STOP;                 // Bayt bitince STOP gitsin
        if (!wait_flag(SR1_RXNE)) return fail();
        buf[0] = (uint8_t)I2C1_DR;
        return true;
    }

    (void)I2C1_SR2;                           // ADDR'i sil -> baytlar gelmeye başlar

    /* 3) Baytları al. Sondan bir önceki alınınca "yeter" + STOP'u hazırla. */
    for (uint32_t i = 0; i < len; i++) {
        if (!wait_flag(SR1_RXNE)) return fail();   // Bayt geldi mi?
        buf[i] = (uint8_t)I2C1_DR;                  // Al

        if (i == len - 2u) {                        // Sıradaki bayt sonuncu:
            I2C1_CR1 &= ~CR1_ACK;                   //   ondan sonra "yeter" (NACK) de
            I2C1_CR1 |= CR1_STOP;                   //   ve STOP gönder
        }
    }
    return true;                              // 4) STOP zaten son baytla birlikte gitti
}

uint32_t i2c_lines(void)
{
    uint32_t r = 0;
    if (GPIOB_IDR & (1u << 8)) r |= 1u;      // SCL
    if (GPIOB_IDR & (1u << 9)) r |= 2u;      // SDA
    if (I2C1_SR2 & SR2_BUSY)   r |= 4u;
    return r;
}
