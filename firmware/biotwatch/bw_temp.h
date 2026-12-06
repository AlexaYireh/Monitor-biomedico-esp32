// bw_temp.h
// Modulo de temperatura: sonda DS18B20 (1-Wire), lectura sin bloquear
#pragma once
#include <Arduino.h>

bool tempInit();        // false si no encuentra la sonda
void tempUpdate();      // llamar en cada vuelta del loop
bool tempValida();      // true si hay una lectura reciente (menos de 6 s)
float tempGet();        // ultima temperatura en grados C