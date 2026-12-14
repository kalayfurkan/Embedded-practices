#ifndef SPI_H
#define SPI_H

#include <stdint.h>
#include <stdbool.h>

void spi_init(void);
uint8_t spi_transfer(uint8_t tx);    // tx'i gönderir, gelen baytı döner
void spi_cs_low(void);               // PB6 = 0: cihazı seç
void spi_cs_high(void);              // PB6 = 1: işlemi bitir
#endif
