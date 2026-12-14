#include "uart.h"

#define RCC_AHB1ENR   (*(volatile uint32_t *)0x40023830)  // RCC AHB1 saat açma (GPIOAEN = bit0)
#define RCC_APB1ENR   (*(volatile uint32_t *)0x40023840)  // RCC APB1 saat açma (USART2EN = bit17)
#define GPIOA_MODER   (*(volatile uint32_t *)0x40020000)  // GPIOA mod register'ı
#define GPIOA_AFRL    (*(volatile uint32_t *)0x40020020)  // GPIOA AFR[0]: pin 0–7, pin başına 4 bit

#define USART2_SR     (*(volatile uint32_t *)0x40004400)  // Durum: TXE=bit7, TC=bit6, RXNE=bit5
#define USART2_DR     (*(volatile uint32_t *)0x40004404)  // Veri: yaz = gönder, oku = al
#define USART2_BRR    (*(volatile uint32_t *)0x40004408)  // Baud hızı: [15:4] mantissa, [3:0] fraction
#define USART2_CR1    (*(volatile uint32_t *)0x4000440C)  // Kontrol: UE=bit13, TE=bit3, RE=bit2
#define USART2_RXNE	  ((USART2_SR & (1u << 5)))

#define NVIC_ISER1 (*(volatile uint32_t *) 0xE000E104)
/*
 * Baud hesabı (RM0390, "Fractional baud rate generation"), OVER8 = 0:
 *   USARTDIV = f_APB1 / (16 * baud) = 16 000 000 / (16 * 115200) = 8.6806
 *   Mantissa = 8
 *   Fraction = 0.6806 * 16 = 10.89 -> 11 (0xB)
 *   BRR      = (8 << 4) | 11 = 0x8B
 *   Gerçek baud = 16 000 000 / (16 * 8.6875) = 115108 -> hata %0.08 (sorunsuz)
 * NOT: Saat 16 MHz'den farklı olursa (ör. PLL ile 180 MHz) bu değer yeniden hesaplanmalı.
 */
#define UART_BRR_115200_16MHZ   ((8u << 4) | 11u)

#define RX_BUF_SIZE 64
static volatile char     rx_buf[RX_BUF_SIZE];
static volatile uint32_t rx_head = 0;   // kesme buraya yazar
static volatile uint32_t rx_tail = 0;   // uart_getc buradan okur


void uart_init(void)
{
    /* 1) Saatler: önce saat, sonra register erişimi. Saati kapalı birime yazılan değer kaybolur. */
    RCC_AHB1ENR |= (1u << 0);                             // GPIOA saatini aç
    (void)RCC_AHB1ENR;                                    // Boş okuma: saat oturana kadar bekle (errata)
    RCC_APB1ENR |= (1u << 17);                            // USART2 saatini aç
    (void)RCC_APB1ENR;                                    // Boş okuma: saat oturana kadar bekle (errata)

    /* 2) Pinleri USART2'ye bağla: önce AF numarasını seç, sonra pini AF moduna al.
     *    (Ters sırada yapılırsa pin bir an AF0'a bağlı kalır.) */
    GPIOA_AFRL  &= ~((0xFu << 8) | (0xFu << 12));         // AFRL2 [11:8] ve AFRL3 [15:12] temizle
    GPIOA_AFRL  |=  ((7u << 8)   | (7u << 12));           // PA2 = AF7 (USART2_TX), PA3 = AF7 (USART2_RX)
    GPIOA_MODER &= ~((3u << 4)   | (3u << 6));            // MODER2 [5:4] ve MODER3 [7:6] temizle
    GPIOA_MODER |=  ((2u << 4)   | (2u << 6));            // PA2, PA3 = alternatif fonksiyon (10)

    /* 3) USART2 ayarı: UE kapalıyken yap. */
    USART2_CR1 = 0u;                                      // UE=0, M=0 (8 bit), PCE=0 (parity yok), OVER8=0 (16x örnekleme)
    USART2_BRR = UART_BRR_115200_16MHZ;                   // 115200 baud @ 16 MHz -> 0x8B
                                                          // CR2 reset değeri: STOP=00 -> 1 stop bit (8N1)

    /* 4) UE, TE ve RE'yi birlikte aç. TE=1 olunca hat önce bir "idle frame" gönderir. */
    USART2_CR1 = (1u << 13) | (1u << 3) | (1u << 2) | (1u << 5);      // UE=USART aç, TE=verici aç, RE=alıcı aç, RXNEIE=karakter gelince kesme
    NVIC_ISER1 = (1u << 6);                               // NVIC: IRQ 38 (USART2) = ISER1 bit 6 (0 yazmanın etkisi yok, |= gerekmez)
}

void uart_putc(char c)
{
    while ((USART2_SR & (1u << 7)) == 0);   // TXE=1 olana kadar bekle (DR boşalsın)
    USART2_DR = c;                           // Yaz -> gönderim başlar, TXE otomatik 0 olur
}

void uart_puts(const char *s)
{
    while (*s != '\0') {
        uart_putc(*s);
        s++;
    }
}

/*
 * uint32_t sayıyı onluk tabanda (ASCII rakamlar olarak) gönderir.
 * Örnek: 12345 -> '1' '2' '3' '4' '5'
 *
 * x % 10 son basamağı verir, x / 10 son basamağı atar.
 * Basamaklar tersten çıktığı için (5,4,3,2,1) önce buf'a biriktirip sondan başa gönderiyoruz.
 */
void uart_put_u32(uint32_t x)
{
    char buf[10];                             // uint32_t en fazla 4294967295 -> 10 basamak
    uint32_t i = 0;

    do {                                      // do-while: x = 0 iken de bir kez döner -> "0" yazılır
        buf[i] = (char)('0' + (x % 10u));     // Son basamak -> ASCII karakter ('0' = 48, '1' = 49, ...)
        i++;
        x /= 10u;                             // Son basamağı at
    } while (x != 0u);

    while (i > 0u) {                          // Ters sırada gönder: en anlamlı basamak önce
        i--;
        uart_putc(buf[i]);
    }
}

bool uart_getc(char *c){
	if (rx_head == rx_tail) {           // head == tail → kuyruk boş
	        return false;
	}
	*c = rx_buf[rx_tail];
	 rx_tail = (rx_tail + 1u) % RX_BUF_SIZE;
	 return true;
}

/*
 * USART2 kesmesi (IRQ 38). Donanım çağırır: parametre almaz, değer döndürmez.
 * Veri DONANIMDAN (USART2_DR) gelir, main'e ortak kuyruk (rx_buf) üzerinden gider.
 */
void USART2_IRQHandler(void){
	if (USART2_RXNE){                                     // RXNE 1 mi? (makro 0 ya da 32 verir, == 1 ile KARŞILAŞTIRMA)
		char c = (char)USART2_DR;                         // HER ZAMAN oku: RXNE'yi temizler, yoksa kesme sonsuza kadar tekrar gelir
		uint32_t next = (rx_head + 1u) % RX_BUF_SIZE;
		if (next != rx_tail){                             // Kuyrukta yer varsa koy
			rx_buf[rx_head] = c;
			rx_head = next;
		}                                                 // Doluysa karakter atılır (ama DR yine de okundu)
	}
}
