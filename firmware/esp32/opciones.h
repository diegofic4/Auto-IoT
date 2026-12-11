#pragma once

// 0: motores DC con puente H L298N. 1: dos servos de tracción continua.
#define AUTO_IOT_USE_SERVOS 0

// 1: dos motores DC independientes en L298N (Canal A: IO25/26/27 + Canal B: IO32/33/13 con giro Izq/Der).
// 0: un solo motor DC en Canal A del L298N.
#define AUTO_IOT_USE_DUAL_DC 1

// Habilitar solo si está conectada la OLED SSD1306 por I2C.
#define AUTO_IOT_USE_OLED 0
