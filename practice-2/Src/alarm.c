#include "alarm.h"
#include <stdint.h>
#include <stdbool.h>


static uint8_t alarm_h, alarm_m;     // Alarm saati
static bool    enabled = false;      // Alarm kurulu mu?
static bool	   is_fired = false;
void alarm_set(uint8_t h, uint8_t m) {
	alarm_h=h;
	alarm_m=m;
	enabled=true;
	is_fired=false;
}

void alarm_off(void) {
    enabled=false;
}

/* Şu anki saat verilir. Alarmın çalma ANI geldiyse true döner. */
bool alarm_is_time(uint8_t h, uint8_t m) {
	if(!enabled) return false;

	if(h==alarm_h && m==alarm_m && !is_fired){
		is_fired=true;
		return true;
	}else if(!(h==alarm_h && m==alarm_m)){
		is_fired=false;
		return false;
	}
	return false;
}
