#ifndef BUZZER_H
#define BUZZER_H

#include <stdint.h>

/* Pasif buzzer: PA0 (Arduino A0) = TIM2_CH1 (AF1), PWM ile kare dalga. */

void buzzer_init(void);               // TIM2 + PA0 ayarı, sessiz başlar
void buzzer_on(uint32_t freq_hz, uint32_t volume); // freq: ton (Hz), volume: 1..500 (duty, binde)
void buzzer_off(void);                // Sustur

#endif
