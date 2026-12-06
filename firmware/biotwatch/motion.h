// motion.h
// Modulo del MPU-6050: aceleracion a 50 Hz y deteccion de movimiento
#pragma once
#include <Arduino.h>

struct MotionResumen {
  float accMax;   // magnitud maxima de la aceleracion desde el ultimo resumen (g)
  float accMin;   // magnitud minima (g)
  int muestras;   // lecturas buenas acumuladas
};

bool motionInit();                     // false si no encuentra el sensor
uint8_t motionDireccion();             // direccion I2C detectada (0x68 o 0x69)
void motionUpdate();                   // llamar en cada vuelta del loop; lee cada 20 ms (50 Hz)
MotionResumen motionTomarResumen();    // devuelve el resumen y lo reinicia
bool motionHayMovimiento();            // true si hubo movimiento brusco en los ultimos 4 s