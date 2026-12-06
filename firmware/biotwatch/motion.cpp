// motion.cpp (v2: deteccion de movimiento)
#include "motion.h"
#include "fall.h"
#include <Wire.h>

static uint8_t mpuDir = 0x68;
static const unsigned long PERIODO_MPU_MS = 20;   // una lectura cada 20 ms = 50 Hz
static unsigned long ultimoMpu = 0;
static float accMax = 0;
static float accMin = 99;
static int muestras = 0;

// Deteccion de movimiento: variacion de la aceleracion dentro de una ventana de 1 s
static const float UMBRAL_MOVIMIENTO_G = 0.10;           // mayor a esto = movimiento
static const unsigned long MEMORIA_MOVIMIENTO_MS = 4000; // el aviso dura 4 s
static unsigned long inicioVentana = 0;
static float ventanaMax = 0;
static float ventanaMin = 99;
static unsigned long ultimoMovimiento = 0;               // 0 = nunca hubo

static bool mpuExiste(uint8_t d) {
  Wire.beginTransmission(d);
  return Wire.endTransmission() == 0;
}

static void mpuEscribir(uint8_t reg, uint8_t valor) {
  Wire.beginTransmission(mpuDir);
  Wire.write(reg);
  Wire.write(valor);
  Wire.endTransmission();
}

static int16_t leer16() {              // une dos bytes en un numero de 16 bits con signo
  int16_t alto = Wire.read();
  int16_t bajo = Wire.read();
  return (alto << 8) | bajo;
}

// Devuelve la magnitud total de la aceleracion en g, o -1 si la lectura falla
static float mpuLeerMagnitud() {
  Wire.beginTransmission(mpuDir);
  Wire.write(0x3B);                    // primer registro de aceleracion
  if (Wire.endTransmission(false) != 0) return -1;
  if (Wire.requestFrom(mpuDir, (uint8_t)6) != 6) return -1;
  float ax = leer16() / 4096.0;        // rango +-8 g: 4096 unidades por g
  float ay = leer16() / 4096.0;
  float az = leer16() / 4096.0;
  return sqrt(ax * ax + ay * ay + az * az);
}

bool motionInit() {
  if (mpuExiste(0x68)) mpuDir = 0x68;
  else if (mpuExiste(0x69)) mpuDir = 0x69;
  else return false;
  mpuEscribir(0x6B, 0x00);             // despierta el chip (arranca dormido)
  delay(100);
  mpuEscribir(0x1C, 0x10);             // acelerometro en rango +-8 g
  return true;
}

uint8_t motionDireccion() {
  return mpuDir;
}

void motionUpdate() {
  if (millis() - ultimoMpu < PERIODO_MPU_MS) return;
  ultimoMpu = millis();
  float mag = mpuLeerMagnitud();
  if (mag >= 0) {
    if (mag > accMax) accMax = mag;
    if (mag < accMin) accMin = mag;
    muestras++;
    fallProcesar(mag);
    if (mag > ventanaMax) ventanaMax = mag;
    if (mag < ventanaMin) ventanaMin = mag;
    // Se marca en cuanto la variacion supera el umbral, sin esperar a que cierre la ventana de 1 s
    if ((ventanaMax - ventanaMin) > UMBRAL_MOVIMIENTO_G) ultimoMovimiento = millis();
  }

  // Cada segundo: si la aceleracion vario mucho, hubo movimiento
  if (millis() - inicioVentana >= 1000) {
    if (ventanaMax > 0 && (ventanaMax - ventanaMin) > UMBRAL_MOVIMIENTO_G) {
      ultimoMovimiento = millis();
    }
    ventanaMax = 0;
    ventanaMin = 99;
    inicioVentana = millis();
  }
}

MotionResumen motionTomarResumen() {
  MotionResumen r;
  r.accMax = accMax;
  r.accMin = accMin;
  r.muestras = muestras;
  accMax = 0;
  accMin = 99;
  muestras = 0;
  return r;
}

bool motionHayMovimiento() {
  return ultimoMovimiento != 0 && (millis() - ultimoMovimiento) < MEMORIA_MOVIMIENTO_MS;
}