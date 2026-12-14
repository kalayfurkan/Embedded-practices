#ifndef UART_H
#define UART_H

#include <stdint.h>
#include <stdbool.h>

void uart_init(void);                // USART2: PA2=TX, PA3=RX, 115200 baud, 8N1 (ST-LINK sanal COM portu)
void uart_putc(char);
void uart_puts(const char*);
void uart_put_u32(uint32_t x);       // Sayıyı onluk tabanda yazar (ör. 12345 -> "12345")
bool uart_getc(char*);
#endif
