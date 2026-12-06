// payload.cpp
#include "payload.h"
#include <ArduinoJson.h>

size_t payloadConstruir(char* salida, size_t tam, const PayloadDatos& d) {
#if ARDUINOJSON_VERSION_MAJOR >= 7
  JsonDocument doc;                  // ArduinoJson 7: memoria dinamica
#else
  StaticJsonDocument<384> doc;       // ArduinoJson 6
#endif

  doc["device_id"] = d.deviceId;
  doc["ts"] = d.ts;
  if (d.tieneSpo2) doc["spo2"] = d.spo2;      // siempre decimal (97.0)
  if (d.tieneHr)   doc["hr"] = d.hr;
  if (d.tieneTemp) doc["temp_c"] = d.tempC;
  doc["alarm"] = d.alarm;
  doc["alarm_reason"] = d.alarmReason;
  doc["state"] = d.state;
  doc["finger"] = d.finger;
  doc["fall"] = d.fall;
  if (d.fall) doc["fall_g"] = d.fallG;
  doc["rssi"] = d.rssi;

  return serializeJson(doc, salida, tam);
}