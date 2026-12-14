#include "spi.h"

#define SPI_CR1 (*(volatile uint32_t*) 0x40013000)
#define SPI_SR (*(volatile uint32_t*) 0x40013008)
#define SPI_DR (*(volatile uint32_t*) 0x4001300C)

#define RCC_APB2ENR (*(volatile uint32_t*) 0x40023844)
#define RCC_AHB1ENR (*(volatile uint32_t*) 0x40023830)

#define GPIOB_MODER (*(volatile uint32_t*) 0x40020400)
#define GPIOB_ODR (*(volatile uint32_t*) 0x40020414)
#define GPIOB_AFRL (*(volatile uint32_t*) 0x40020420)

void spi_init(void){
	RCC_APB2ENR |= (1u << 12);
	(void)RCC_APB2ENR;
	RCC_AHB1ENR |= (1u<<1);
	(void)RCC_AHB1ENR;

	/* PB3 SCK, PB4 MISO, PB5 MOSI -> AF5 */
	GPIOB_MODER &=~((3u << 6) | (3u << 8) | (3u << 10));
	GPIOB_MODER |= (2u << 6) | (2u << 8) | (2u << 10);

	GPIOB_AFRL &=~((15u << 12) | (15u << 16) | (15u << 20));
	GPIOB_AFRL |= ((5u << 12) | (5u << 16) | (5u << 20));

	/* PB6 CS -> normal çıkış, boşta 1 (önce ODR, sonra MODER: çıkış açılır açılmaz 0'a düşmesin) */
	GPIOB_ODR |= (1u << 6);
	GPIOB_MODER &= ~(3u << 12);
	GPIOB_MODER |= (1u << 12);

	/* Önce ayarlar: master, BR=011 (16 MHz / 16 = 1 MHz), mod 0,
	 * SSM=1 + SSI=1: NSS pini yok, SPI'a "NSS hep 1" de -> MODF olmaz, master'da kalır */
	SPI_CR1 = (1u << 9) | (1u << 8) | (3u << 3) | (1u << 2);

	/* En son aç */
	SPI_CR1 |= (1u << 6);
}

/* Bir bayt takası: tx gider, karşılığında gelen bayt döner. CS'ye dokunmaz. */
uint8_t spi_transfer(uint8_t tx){
	while( (SPI_SR & (1u << 1)) == 0 );   // TXE: gönderme kutusu boş mu?
	SPI_DR = tx;                          // Gönder (takas başlar)
	while( (SPI_SR & (1u << 0)) == 0 );   // RXNE: karşıdan bayt geldi mi?
	return (uint8_t)SPI_DR;               // Al
}

/* CS (PB6): bir işlemin başında 0, sonunda 1. Arada istediğin kadar spi_transfer. */
void spi_cs_low(void){
	GPIOB_ODR &= ~(1u << 6);
}

void spi_cs_high(void){
	GPIOB_ODR |= (1u << 6);
}
