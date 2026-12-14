# Practice 2 – Bare-Metal Alarm Clock + Mini Weather Station

An alarm clock and temperature/pressure station on an STM32 Nucleo-F446RE, written **without HAL**: every peripheral is configured directly through registers, using the reference manual (RM0390) and the datasheets.

It is controlled from a serial console (115200 baud, over the ST-LINK USB port).

## Features

- Real-time clock (DS1307) over **I2C**
- Temperature and pressure (BMP280) over **SPI**
- Alarm: rings for 5 s, the user button silences it
- 24C32 EEPROM read/write with page-boundary handling
- Buzzer driven by **TIM2 PWM**
- Interrupt-driven UART console and button (EXTI)
- Non-blocking main loop (no `delay` while running)

## Hardware

| Module | Pin | Nucleo |
|---|---|---|
| DS1307 + 24C32 (Tiny RTC) | VCC / GND | 5V / GND |
| | SCL / SDA | D15 (PB8) / D14 (PB9) |
| BMP280 | VCC / GND | 3V3 / GND |
| | SCL (SCK) / SDA (MOSI) / SDO (MISO) / CSB | D3 (PB3) / D4 (PB5) / D5 (PB4) / D10 (PB6) |
| Passive buzzer | VCC / GND / I/O | IOREF / GND / A0 (PA0) |

## Console commands

```
TIME             read the clock
SET 14:30:00     set the clock
ALARM 07:30      set the alarm
ALARM OFF        disable the alarm
TEMP             temperature (°C) and pressure (hPa)
EEW 100 42       write 42 to EEPROM address 100
EER 100 8        read 8 bytes from EEPROM address 100
I2C              line levels + I2C address scan (diagnostics)
BUZ ON / OFF     buzzer test
VOL 1..500       buzzer volume (PWM duty, per mille)
LED ON / OFF     user LED
TICK             ms since boot
HELP             list of commands
```

## Project structure

```
Src/  Inc/
  bsp      LED, button (EXTI), SysTick
  uart     USART2, RX interrupt + ring buffer
  cmd      console command parser
  buzzer   TIM2 PWM
  i2c      I2C1 driver (master, 100 kHz)
  spi      SPI1 driver (mode 0, 1 MHz)
  ds1307   RTC driver (BCD conversion)
  bmp280   sensor driver + Bosch compensation formula
  eeprom   24C32 driver (page write, ACK polling)
  alarm    alarm logic
  main     init + main loop
```

Layers: **peripheral driver** (i2c, spi) → **device driver** (ds1307, bmp280, eeprom) → **application** (alarm, cmd, main).

## Build

Open the folder as a project in STM32CubeIDE (*File → Import → Existing Projects into Workspace*), then Build and Run.

## Notes

- **I2C BUSY flag stuck:** on first power-up the I2C1 BUSY bit stayed set even though both SCL and SDA were high, so no transfer could start. The `I2C` diagnostic command showed this. Fixed with a peripheral software reset (`SWRST`) during init, plus a recovery path at run time (a known STM32F4 issue).
- **EEPROM page write:** a write that crosses a page boundary wraps to the start of the page, so the driver splits writes at page boundaries.
