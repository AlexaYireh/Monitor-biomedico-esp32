// bw_temp.cpp
#include "bw_temp.h"
#include <OneWire.h>
#include <DallasTemperature.h>

static const int PIN_DS18B20 = 4;                       // pin de DATA; cambialo si usas otro
static const unsigned long PERIODO_MS = 2000;           // una medicion cada 2 s
static const unsigned long ESPERA_CONVERSION_MS = 800;  // a 12 bits la conversion tarda hasta 750 ms

static OneWire oneWire(PIN_DS18B20);
static DallasTemperature sensores(&oneWire);

static float ultimaTemp = 0;
static bool valida = false;
static unsigned long ultimaLecturaOk = 0;   // 0 = todavia no hay lectura buena
static unsigned long tPedido = 0;
static unsigned long tUltimoCiclo = 0;
static bool esperando = false;

bool tempInit() {
  sensores.begin();
  sensores.setResolution(12);
  sensores.setWaitForConversion(false);     // no esperar: la resultado se lee mas tarde
  return sensores.getDeviceCount() > 0;
}

void tempUpdate() {
  unsigned long ahora = millis();
  if (!esperando) {
    if (ahora - tUltimoCiclo >= PERIODO_MS) {
      tUltimoCiclo = ahora;
      sensores.requestTemperatures();       // lanza la conversion y regresa enseguida
      tPedido = ahora;
      esperando = true;
    }
  } else if (ahora - tPedido >= ESPERA_CONVERSION_MS) {
    esperando = false;
    float t = sensores.getTempCByIndex(0);
    // -127 = sensor no responde; 85.0 = valor de arranque, no es una medicion real
    if (t != DEVICE_DISCONNECTED_C && t != 85.0f) {
      ultimaTemp = t;
      ultimaLecturaOk = ahora;
    }
  }
  valida = (ultimaLecturaOk != 0) && (ahora - ultimaLecturaOk < 6000);
}

bool tempValida() {
  return valida;
}

float tempGet() {
  return ultimaTemp;
}