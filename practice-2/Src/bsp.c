#include "bsp.h"

#define RCC_AHB1ENR   (*(volatile uint32_t *)0x40023830)  // RCC AHB1 saat açma register'ı
#define GPIOA_MODER   (*(volatile uint32_t *)0x40020000)  // GPIOA mod register'ı
#define GPIOA_ODR     (*(volatile uint32_t *)0x40020014)  // GPIOA çıkış data register'ı
#define GPIOC_MODER   (*(volatile uint32_t *)0x40020800)  // GPIOC mod register'ı
#define GPIOC_IDR     (*(volatile uint32_t *)0x40020810)  // GPIOC giriş data register'ı
#define STK_CTRL      (*(volatile uint32_t *)0xE000E010)  // SysTick kontrol register'ı
#define STK_LOAD      (*(volatile uint32_t *)0xE000E014)  // SysTick yeniden yükleme değeri
#define STK_VAL       (*(volatile uint32_t *)0xE000E018)  // SysTick anlık sayaç değeri
#define SCB_CPACR     (*(volatile uint32_t *)0xE000ED88)  // Coprocessor Access Control (PM0214, 4.6.1)

#define RCC_APB2ENR    (*(volatile uint32_t *)0x40023844) // RCC APB2 saat açma (SYSCFGEN = bit14)         RM 6.3.14, s.148
#define SYSCFG_EXTICR4 (*(volatile uint32_t *)0x40013814) // EXTI12..15 hangi porta bağlı? (4 bit/hat)     RM 8.2.6,  s.196
#define EXTI_IMR       (*(volatile uint32_t *)0x40013C00) // Hat başına kesme izni                         RM 10.3.1, s.243
#define EXTI_FTSR      (*(volatile uint32_t *)0x40013C0C) // Düşen kenar seçimi                            RM 10.3.4, s.244
#define EXTI_PR        (*(volatile uint32_t *)0x40013C14) // Bekleyen kesme bayrakları (1 yazarak temizlenir) RM 10.3.6, s.245
#define NVIC_ISER1     (*(volatile uint32_t *)0xE000E104) // NVIC kesme 32..63 açma                         PM 4.3.2,  s.210

volatile uint32_t ms_ticks = 0;                           // Geçen milisaniye sayısı
static volatile bool button_event = false;                // EXTI kesmesi "butona basıldı" diye buraya yazar, main okur

/*
 * Startup dosyası (Reset_Handler) bu fonksiyonu main'den ÖNCE çağırır.
 * Startup'ta .weak olarak tanımlı; burada yazınca onun yerine bu kullanılır.
 * DİKKAT: Bu noktada .data/.bss henüz hazırlanmadı -> burada global değişken kullanma.
 */
void SystemInit(void)
{
    /* FPU = Cortex-M4'te CP10 ve CP11 adlı iki "yardımcı işlemci".
     * Reset sonrası ikisine de erişim kapalı (00) -> ilk float komutunda UsageFault/HardFault.
     * CPACR'de her biri için 2 bit var: CP10 = bit 21:20, CP11 = bit 23:22
     *   00 = erişim yok, 01 = sadece privileged, 11 = tam erişim
     * 0xF << 20 -> dört biti birden 1 yapar: CP10 = 11, CP11 = 11 */
    SCB_CPACR |= (0xFu << 20);

    /* DSB: register yazımının tamamlanmasını bekle.
     * ISB: işlemcinin komut hattını boşalt, sonraki komutlar yeni ayarla çalışsın.
     * (ARM'ın CPACR değiştikten sonra önerdiği sıra) */
    __asm volatile ("dsb");
    __asm volatile ("isb");
}

void led_init(void)
{
    RCC_AHB1ENR |= (1u << 0);                             // GPIOA saatini aç
    (void)RCC_AHB1ENR;                                    // Boş okuma: saat oturana kadar bekle (errata)
    GPIOA_ODR   &= ~(1u << 5);                            // PA5 çıkışını 0 yap -> LED başlangıçta sönük
    GPIOA_MODER &= ~(3u << 10);                           // MODER5 bitlerini temizle
    GPIOA_MODER |=  (1u << 10);                           // PA5 = genel amaçlı çıkış (MODER5 = 01)
}
void turn_on_led(void){GPIOA_ODR |= (1u << 5);}
void turn_off_led(void){GPIOA_ODR   &= ~(1u << 5);}
void toggle_led(void){GPIOA_ODR ^= (1u << 5);}           // Sadece 5. biti çevir

void button_init(void)
{
    RCC_AHB1ENR |= (1u << 2);                             // GPIOC saatini aç
    (void)RCC_AHB1ENR;                                    // Boş okuma: saat oturana kadar bekle (errata)
    GPIOC_MODER &= ~(3u << 26);                           // PC13 = giriş (MODER13 = 00), pull-up kartta harici
}

bool button_pressed(void)
{
    return !(GPIOC_IDR & (1u << 13));                     // B1 aktif düşük: basılıyken pin 0 okunur
}

/*
 * PC13 (B1) için düşen kenar kesmesini açar. Önce button_init() çağrılmış olmalı (GPIOC saati + giriş modu).
 * Yol: PC13 -> SYSCFG (port seçimi) -> EXTI hat 13 (kenar + izin) -> NVIC (IRQ 40) -> EXTI15_10_IRQHandler
 */
void button_irq_init(void)
{
    /* 1) SYSCFG saatini aç. EXTI'nin kendi saat biti yok; port seçimini yapan SYSCFG'nin var. */
    RCC_APB2ENR |= (1u << 14);                            // SYSCFGEN
    (void)RCC_APB2ENR;                                    // Boş okuma: saat oturana kadar bekle (errata)

    /* 2) EXTI hat 13'ü C portuna bağla. EXTICR4: hat 12 = bit 3:0, hat 13 = bit 7:4
     *    0000 = PA, 0001 = PB, 0010 = PC ... */
    SYSCFG_EXTICR4 &= ~(0xFu << 4);                       // EXTI13 alanını temizle
    SYSCFG_EXTICR4 |=  (0x2u << 4);                       // EXTI13 = 0010 -> PC13

    /* 3) Düşen kenarda tetikle: basınca pin 1 -> 0 iner (aktif düşük). */
    EXTI_FTSR |= (1u << 13);

    /* 4) Önceden kalmış bir bayrak varsa temizle (açar açmaz boş yere kesme gelmesin). 1 yazarak temizlenir. */
    EXTI_PR = (1u << 13);

    /* 5) Hat 13'ün kesme iznini aç. */
    EXTI_IMR |= (1u << 13);

    /* 6) NVIC: EXTI15_10 = IRQ 40 (RM Table 38, s.237) -> ISER1, bit 40 - 32 = 8. 0 yazmanın etkisi yok. */
    NVIC_ISER1 = (1u << 8);
}

/*
 * EXTI hat 10..15'in ORTAK kesmesi. Hangi hattın tetiklediğine EXTI_PR'den bakılır.
 * Kısa tutuldu: sadece bayrağı temizler ve main'e haber verir. Asıl iş main'de.
 */
void EXTI15_10_IRQHandler(void)
{
    if (EXTI_PR & (1u << 13)) {                           // Hat 13 mü?
        EXTI_PR = (1u << 13);                             // Bayrağı temizle: 1 YAZ, |= DEĞİL (|= diğer bekleyen hatları da silerdi)
        button_event = true;                              // main'e haber ver
    }
}

bool button_take_event(void)
{
    if (button_event) {                                   // ISR bayrak kaldırmış mı?
        button_event = false;                             // Olayı "tüket": bir sonraki çağrı tekrar true görmesin
        return true;
    }
    return false;
}

void systick_init(void)
{
    STK_LOAD = 16000u - 1u;                               // 16 MHz HSI / 16000 = 1 kHz -> 1 ms
    STK_VAL  = 0u;                                        // Sayacı sıfırla
    STK_CTRL = (1u << 2) | (1u << 1) | (1u << 0);         // CLKSOURCE=işlemci saati, TICKINT=kesme açık, ENABLE=başlat
}

void SysTick_Handler(void)
{
    ms_ticks++;                                           // Her 1 ms'de bir artır
}

void delay_ms(uint32_t ms){
	uint32_t current_time=ms_ticks;
			while(ms_ticks-current_time < ms);
}

/* Beklemez: her çağrıda "süre doldu mu?" diye bakar, dolduysa LED'i çevirir.
 * (Eskisi delay_ms ile 250 ms bekliyordu; o sırada döngüdeki her şey donuyordu.) */
void blink_by_button(void){
	static uint32_t last = 0;
	uint32_t period = button_pressed() ? 50u : 250u;
	if (ms_ticks - last >= period) {
		last = ms_ticks;
		toggle_led();
	}
}
