#ifndef CMD_H
#define CMD_H

#include <stdint.h>
#include <stdbool.h>

/*
 * Komut satırı katmanı (uygulama).
 * uart.c'den karakter alır, satırda biriktirir, satırı komut olarak çözer.
 * Donanımla doğrudan konuşmaz: sadece uart_* ve bsp fonksiyonlarını kullanır.
 */

/*
 * Kuyruktaki karakterleri okuyup line[] içinde biriktirir. BEKLEMEZ (non-blocking).
 *   line : satırın yazılacağı dizi
 *   max  : dizinin boyutu (sizeof(line)), '\0' için 1 yer dahil
 * Dönüş: Enter gelip satır tamamlandıysa true (line '\0' ile bitmiş olur),
 *        henüz tamamlanmadıysa false.
 */
bool cmd_read_line(char *line, uint32_t max);

/*
 * Tamamlanmış bir satırı komut olarak işler.
 *   line : '\0' ile biten komut metni (ör. "LED ON")
 */
void cmd_handle(const char *line);

#endif
