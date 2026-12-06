// hr_spo2.h
// Modulo del MAX30102: BPM (checkForBeat) y SpO2 (algoritmo de Maxim)
#pragma once
#include <Arduino.h>

struct HrSpo2Data {
  long ir;                   // ultima lectura infrarroja
  bool dedo;                 // true si hay dedo sobre el sensor
  unsigned long msConDedo;   // milisegundos seguidos con el dedo puesto (0 = sin dedo)
  int bpm;                   // BPM promedio de los ultimos latidos medidos (0 = sin dato)
  int spo2;                  // % calculado por el algoritmo
  bool spo2Valido;           // bandera del algoritmo (NO garantiza que la lectura sea buena)
  bool listo;                // true cuando ya se lleno la primera ventana de 4 s
};

bool hrSpo2Init();             // false si no encuentra el sensor
void hrSpo2Update();           // llamar en cada vuelta del loop
HrSpo2Data hrSpo2Get();        // estado actual
bool hrSpo2NuevoCalculo();     // true una vez por segundo, cuando se recalculo el SpO2
int hrSpo2Progreso();          // muestras acumuladas (0..100) mientras se llena la ventana