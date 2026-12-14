#ifndef BSP_H
#define BSP_H

#include <stdint.h>
#include <stdbool.h>

extern volatile uint32_t ms_ticks;   // SysTick her 1 ms'de bunu 1 artırır

void led_init(void);                 // PA5 (LD2) çıkış olarak ayarlanır
void turn_on_led(void);              // LD2'yi yak
void turn_off_led(void);             // LD2'yi söndür
void toggle_led(void);               // LD2'nin durumunu tersine çevir
void button_init(void);              // PC13 (B1) giriş olarak ayarlanır
bool button_pressed(void);           // Buton basılıysa true, değilse false döner
void button_irq_init(void);          // PC13 düşen kenar kesmesi (EXTI13 -> IRQ 40). Önce button_init() çağrılmalı.
bool button_take_event(void);        // Butona basıldıysa true döner ve olayı siler
void systick_init(void);             // SysTick 1 ms kesme üretecek şekilde ayarlanır
void delay_ms(uint32_t);
void blink_by_button(void);

#endif
