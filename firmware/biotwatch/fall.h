// fall.h
// Modulo de deteccion de caidas: dos fases (caida libre + impacto) sobre la aceleracion total
#pragma once
#include <Arduino.h>

void fallProcesar(float magG);   // llamar con cada lectura del MPU-6050 (50 Hz)
bool fallNuevoEvento();          // true UNA sola vez por evento detectado
bool fallActivo();               // true durante 6 s despues de un evento
float fallUltimoPicoG();         // pico de aceleracion del ultimo impacto (g)