// payload.h

#pragma once
#include <Arduino.h>

struct PayloadDatos {
  const char* deviceId;
  unsigned long ts;          
  bool tieneSpo2;  float spo2;
  bool tieneHr;    int hr;
  bool tieneTemp;  float tempC;
  bool alarm;
  const char* alarmReason;   // "" si no hay alarma
  const char* state;
  bool finger;
  bool fall;
  float fallG;
  int rssi;
};

size_t payloadConstruir(char* salida, size_t tam, const PayloadDatos& d);