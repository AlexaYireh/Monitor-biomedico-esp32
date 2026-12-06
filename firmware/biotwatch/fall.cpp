// fall.cpp
// Metodo de dos fases con umbrales inferior y superior (Bourke et al., 2007).
// Los valores son una eleccion inicial para un sensor en la muñeca; se ajustan con pruebas.
#include "fall.h"

static const float UMBRAL_CAIDA_LIBRE_G = 0.5;        // fase 1: aceleracion total por debajo de esto
static const int MUESTRAS_CAIDA_LIBRE = 3;            // lecturas seguidas (50 Hz -> ~60 ms)
static const unsigned long VENTANA_IMPACTO_MS = 1000; // tiempo maximo entre fase 1 y fase 2
static const float UMBRAL_IMPACTO_G = 3.0;            // fase 2: aceleracion total por encima de esto
static const unsigned long VENTANA_PICO_MS = 100;     // tiempo para medir el pico del impacto
static const unsigned long ENFRIAMIENTO_MS = 5000;    // despues de un evento, se ignora este tiempo
static const unsigned long ACTIVO_MS = 6000;          // cuanto tiempo se reporta fall=1

enum Estado { REPOSO, CAIDA_LIBRE_VISTA, MIDIENDO_PICO };
static Estado estado = REPOSO;
static int muestrasBajas = 0;
static unsigned long tCaidaLibre = 0;
static unsigned long tImpacto = 0;
static float pico = 0;
static unsigned long tUltimoEvento = 0;               // 0 = nunca hubo
static float ultimoPico = 0;
static bool eventoNuevo = false;

void fallProcesar(float mag) {
  unsigned long ahora = millis();

  // Despues de un evento, se ignora un tiempo para no contar el mismo golpe varias veces
  if (tUltimoEvento != 0 && ahora - tUltimoEvento < ENFRIAMIENTO_MS) {
    estado = REPOSO;
    muestrasBajas = 0;
    return;
  }

  switch (estado) {
    case REPOSO:
      if (mag < UMBRAL_CAIDA_LIBRE_G) {
        muestrasBajas++;
        if (muestrasBajas >= MUESTRAS_CAIDA_LIBRE) {
          estado = CAIDA_LIBRE_VISTA;
          tCaidaLibre = ahora;
        }
      } else {
        muestrasBajas = 0;
      }
      break;

    case CAIDA_LIBRE_VISTA:
      if (mag > UMBRAL_IMPACTO_G) {                   // impacto: empieza a medir el pico
        estado = MIDIENDO_PICO;
        tImpacto = ahora;
        pico = mag;
      } else if (ahora - tCaidaLibre > VENTANA_IMPACTO_MS) {   // no hubo impacto a tiempo
        estado = REPOSO;
        muestrasBajas = 0;
      }
      break;

    case MIDIENDO_PICO:
      if (mag > pico) pico = mag;
      if (ahora - tImpacto >= VENTANA_PICO_MS) {      // evento confirmado
        tUltimoEvento = ahora;
        ultimoPico = pico;
        eventoNuevo = true;
        estado = REPOSO;
        muestrasBajas = 0;
      }
      break;
  }
}

bool fallNuevoEvento() {
  bool r = eventoNuevo;
  eventoNuevo = false;
  return r;
}

bool fallActivo() {
  return tUltimoEvento != 0 && (millis() - tUltimoEvento) < ACTIVO_MS;
}

float fallUltimoPicoG() {
  return ultimoPico;
}