// hr_spo2.cpp (v2: promedio de BPM corregido y tiempo con dedo)
#include "hr_spo2.h"
#include <Wire.h>
#include "MAX30105.h"
#include "heartRate.h"
#include "spo2_algorithm.h"

static const long UMBRAL_DEDO = 15000;   // IR por debajo de esto = no hay dedo

static MAX30105 sensor;

// ---------- BPM por deteccion de latidos ----------
static const byte RATE_SIZE = 4;         // promedio de los ultimos 4 latidos
static byte rates[RATE_SIZE];
static byte rateSpot = 0;
static byte rateCount = 0;               // latidos realmente medidos (0..4)
static long lastBeat = 0;                // 0 = sin latido de referencia
static int bpmAvg = 0;

// ---------- SpO2 (Maxim): ventana de 100 muestras a 25/s = 4 s ----------
static const int32_t BUFFER_LEN = 100;
static uint32_t irBuffer[BUFFER_LEN];
static uint32_t redBuffer[BUFFER_LEN];
static int bufIndex = 0;
static bool bufferLleno = false;
static int nuevas = 0;
static int32_t spo2 = 0;
static int8_t spo2Valido = 0;
static int32_t hrMaxim = 0;              // lo calcula el algoritmo, pero NO lo usamos
static int8_t hrMaximValido = 0;
static bool calculoNuevo = false;

static int decCount = 0;                 // promedio de 4 muestras (100/s -> 25/s)
static uint32_t redAcc = 0, irAcc = 0;
static long ultimoIr = 0;
static unsigned long dedoDesde = 0;      // momento en que se puso el dedo (0 = no hay)

static void reiniciarBpm() {
  lastBeat = 0;
  bpmAvg = 0;
  rateSpot = 0;
  rateCount = 0;
  for (byte i = 0; i < RATE_SIZE; i++) rates[i] = 0;
}

static void procesarBpm(long ir) {
  if (ir < UMBRAL_DEDO) {                // sin dedo: no hay BPM que calcular
    reiniciarBpm();
    return;
  }
  if (checkForBeat(ir)) {
    if (lastBeat != 0) {                 // el primer latido solo sirve de referencia
      long delta = millis() - lastBeat;
      float bpm = 60.0 / (delta / 1000.0);
      if (bpm > 20 && bpm < 255) {
        rates[rateSpot++] = (byte)bpm;
        rateSpot %= RATE_SIZE;
        if (rateCount < RATE_SIZE) rateCount++;
        int suma = 0;
        for (byte i = 0; i < rateCount; i++) suma += rates[i];
        bpmAvg = suma / rateCount;       // solo entre los latidos realmente medidos
      }
    }
    lastBeat = millis();
  }
}

static void agregarMuestra25Hz(uint32_t red, uint32_t ir) {
  if (bufIndex < BUFFER_LEN) {           // todavia llenando la primera ventana
    redBuffer[bufIndex] = red;
    irBuffer[bufIndex] = ir;
    bufIndex++;
    if (bufIndex == BUFFER_LEN) {
      bufferLleno = true;
      nuevas = 25;                       // fuerza el primer calculo
    }
  } else {                               // ventana movil: descarta la mas vieja
    for (int i = 1; i < BUFFER_LEN; i++) {
      redBuffer[i - 1] = redBuffer[i];
      irBuffer[i - 1] = irBuffer[i];
    }
    redBuffer[BUFFER_LEN - 1] = red;
    irBuffer[BUFFER_LEN - 1] = ir;
    nuevas++;
  }
}

bool hrSpo2Init() {
  if (!sensor.begin(Wire, I2C_SPEED_FAST)) return false;
  // brillo 0x0A | promedio 4 | modo rojo+IR | 400 Hz / 4 = 100 muestras/s | pulso 411 | rango 4096
  sensor.setup(0x0A, 4, 2, 400, 411, 4096);
  reiniciarBpm();
  return true;
}

void hrSpo2Update() {
  sensor.check();                        // trae datos nuevos del sensor
  while (sensor.available()) {
    uint32_t red = sensor.getFIFORed();
    uint32_t ir = sensor.getFIFOIR();
    sensor.nextSample();
    ultimoIr = ir;

    procesarBpm(ir);                     // BPM con todas las muestras

    redAcc += red;                       // SpO2 con muestras promediadas de a 4
    irAcc += ir;
    decCount++;
    if (decCount == 4) {
      agregarMuestra25Hz(redAcc / 4, irAcc / 4);
      redAcc = 0;
      irAcc = 0;
      decCount = 0;
    }
  }

  // Cuanto tiempo lleva el dedo puesto
  bool dedoAhora = (ultimoIr >= UMBRAL_DEDO);
  if (dedoAhora && dedoDesde == 0) dedoDesde = millis();
  if (!dedoAhora) dedoDesde = 0;

  if (bufferLleno && nuevas >= 25) {     // una vez por segundo
    nuevas = 0;
    maxim_heart_rate_and_oxygen_saturation(irBuffer, BUFFER_LEN, redBuffer,
                                           &spo2, &spo2Valido,
                                           &hrMaxim, &hrMaximValido);
    calculoNuevo = true;
  }
}

HrSpo2Data hrSpo2Get() {
  HrSpo2Data d;
  d.ir = ultimoIr;
  d.dedo = (ultimoIr >= UMBRAL_DEDO);
  d.msConDedo = (dedoDesde == 0) ? 0 : (millis() - dedoDesde);
  d.bpm = bpmAvg;
  d.spo2 = spo2;
  d.spo2Valido = (spo2Valido == 1);
  d.listo = bufferLleno;
  return d;
}

bool hrSpo2NuevoCalculo() {
  bool r = calculoNuevo;
  calculoNuevo = false;
  return r;
}

int hrSpo2Progreso() {
  return bufIndex;
}