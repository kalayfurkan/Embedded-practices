#ifndef ALARM_H
#define ALARM_H

#include <stdint.h>
#include <stdbool.h>

/* Günlük alarm. Saati bilmez; şu anki saati çağıran verir (ör. DS1307'den). */

void alarm_set(uint8_t h, uint8_t m);       // Alarmı h:m'ye kur ve aç
void alarm_off(void);                       // Alarmı kapat

/* Şu anki saat verilir. Alarm dakikasına girildiyse true döner; aynı dakika içinde bir kez. */
bool alarm_is_time(uint8_t h, uint8_t m);

#endif
