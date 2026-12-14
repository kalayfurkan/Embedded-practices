#include "buzzer.h"

#define RCC_AHB1ENR  (*(volatile uint32_t *)0x40023830)  // GPIOAEN = bit0            RM 6.3.10, s.142
#define RCC_APB1ENR  (*(volatile uint32_t *)0x40023840)  // TIM2EN  = bit0            RM 6.3.13, s.145
#define GPIOA_MODER  (*(volatile uint32_t *)0x40020000)  //                           RM 7.4.1,  s.185
#define GPIOA_AFRL   (*(volatile uint32_t *)0x40020020)  //                           RM 7.4.9,  s.189

#define TIM2_CR1     (*(volatile uint32_t *)0x40000000)  // CEN=bit0, ARPE=bit7       RM 17.4.1,  s.548
#define TIM2_EGR     (*(volatile uint32_t *)0x40000014)  // UG=bit0                  RM 17.4.6,  s.556
#define TIM2_CCMR1   (*(volatile uint32_t *)0x40000018)  // OC1M=6:4, OC1PE=bit3      RM 17.4.7,  s.557
#define TIM2_CCER    (*(volatile uint32_t *)0x40000020)  // CC1E=bit0                 RM 17.4.9,  s.561
#define TIM2_PSC     (*(volatile uint32_t *)0x40000028)  //                           RM 17.4.11, s.563
#define TIM2_ARR     (*(volatile uint32_t *)0x4000002C)  //                           RM 17.4.12, s.563
#define TIM2_CCR1    (*(volatile uint32_t *)0x40000034)  //                           RM 17.4.13, s.564

#define TIM2_TICK_HZ 1000000u                            // PSC=15 -> 16 MHz / 16 = 1 MHz, 1 tık = 1 µs

void buzzer_init(void)
{
    /* 1) Saatler */
    RCC_AHB1ENR |= (1u << 0);                            // GPIOA
    RCC_APB1ENR |= (1u << 0);                            // TIM2
    (void)RCC_APB1ENR;

    /* 2) PA0 -> AF1 (TIM2_CH1), DS Table 11 s.58 */
    GPIOA_AFRL  &= ~(0xFu << 0);
    GPIOA_AFRL  |=  (0x1u << 0);                         // AFRL0 = 0001
    GPIOA_MODER &= ~(3u << 0);
    GPIOA_MODER |=  (2u << 0);                           // MODER0 = 10 (AF)

    /* 3) Sayma kısmı: 1 MHz tık, varsayılan 1 kHz, başlangıçta sessiz (CCR1 = 0) */
    TIM2_PSC  = 15u;
    TIM2_ARR  = 999u;
    TIM2_CCR1 = 0u;                                      // CNT < 0 hiç olmaz -> pin hep 0 -> ses yok

    /* 4) Kanal 1: PWM mode 1 + CCR1 preload, çıkış pine açık */
    TIM2_CCMR1 &= ~((7u << 4) | (3u << 0));              // OC1M ve CC1S temizle (CC1S=00 -> çıkış)
    TIM2_CCMR1 |=  (6u << 4) | (1u << 3);                // OC1M=110, OC1PE=1
    TIM2_CCER  |=  (1u << 0);                            // CC1E: kanal sinyali pine gitsin

    /* 5) ARR preload da açık: frekans değişirken ARR tur ortasında değişmesin.
     *    TIM2 32-bit! ARPE yoksa ve yeni ARR < CNT ise sayaç 2^32'ye kadar sayar (~71 dakika sessizlik). */
    TIM2_CR1 |= (1u << 7);                               // ARPE

    /* 6) Bütün değerleri hemen yükle, sonra başlat */
    TIM2_EGR = (1u << 0);                                // UG
    TIM2_CR1 |= (1u << 0);                               // CEN
}

/*
 * volume = duty, BİNDE (‰) cinsinden, 1..500. 500 (%50) en yüksek ses; küçüldükçe ses kısılır.
 * (Binde 5 ile binde 995 aynı yükseklikte duyulur; 500'ün üstü anlamsız, o yüzden 500'de kesiyoruz.)
 * Örnek 440 Hz'de: 1 ‰ ≈ 2 µs'lik darbe, 5 ‰ ≈ 11 µs, 30 ‰ ≈ 68 µs.
 */
void buzzer_on(uint32_t freq_hz, uint32_t volume)
{
    if (freq_hz < 20u || freq_hz > 20000u) {             // Duyulabilir aralık dışı -> yok say
        return;
    }
    if (volume == 0u) {
        buzzer_off();
        return;
    }
    if (volume > 500u) {
        volume = 500u;
    }
    uint32_t period = TIM2_TICK_HZ / freq_hz;            // Bir turda kaç tık (ör. 440 Hz -> 2272)
    uint32_t high   = period * volume / 1000u;           // Pin kaç tık 1 kalsın
    if (high == 0u) {
        high = 1u;                                       // En az 1 µs, yoksa hiç ses çıkmaz
    }
    TIM2_ARR  = period - 1u;                             // 0..period-1 say
    TIM2_CCR1 = high;
}

void buzzer_off(void)
{
    TIM2_CCR1 = 0u;                                      // Pin sürekli 0 -> ses yok (tur sonunda geçerli olur)
}
