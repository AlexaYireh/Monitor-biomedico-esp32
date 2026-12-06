// biotwatch.ino (v8, payload con ArduinoJson)
// Programa principal: coordina sensores, alarmas y red.
// PROTOTIPO ACADEMICO: no es una medicion clinica.
#include <Wire.h>
#include <time.h>
#include <math.h>
#include "hr_spo2.h"
#include "motion.h"
#include "fall.h"
#include "bw_temp.h"
#include "bw_network.h"
#include "payload.h"
#include "secrets.h"

const int PIN_SDA = 21;
const int PIN_SCL = 22;

const unsigned long ESTABILIZACION_MS = 8000;   // espera tras poner el dedo
const int BPM_MIN = 30;                         // rango plausible de BPM (filtro de calidad)
const int BPM_MAX = 200;
const int SPO2_MIN_PLAUSIBLE = 70;              // filtro de calidad de datos, NO es umbral de alarma
const long IR_MIN_CALIDAD = 20000;              // senal minima para confiar en BPM y SpO2 (eleccion inicial)
const unsigned long ENVIO_MS = 1500;

// Rangos normales (los mismos de la tabla del esquema de datos)
const int   SPO2_MIN_NORMAL = 95;               // % (el maximo es 100)
const int   HR_MIN_NORMAL   = 60;               // lpm
const int   HR_MAX_NORMAL   = 100;
const float TEMP_MIN_NORMAL = 28.0;             // grados C, piel de muneca (ver referencia en el reporte)
const float TEMP_MAX_NORMAL = 37.0;
const int   PERSISTENCIA_S  = 10;               // segundos seguidos fuera de rango antes de activar alarm
const unsigned long TEMP_ESTABILIZACION_MS = 300000;  // la sonda tarda en llegar a la temperatura de la piel

// Guarda los ultimos 5 valores y entrega la mediana: un valor suelto falso no pasa
struct FiltroMediana {
  static const int N = 5;
  int v[N];
  int count = 0;
  int idx = 0;
  void reiniciar() { count = 0; idx = 0; }
  void agregar(int x) {
    v[idx] = x;
    idx = (idx + 1) % N;
    if (count < N) count++;
  }
  bool listo() const { return count >= 3; }     // minimo 3 valores para publicar
  int mediana() const {
    if (count == 0) return 0;
    int c[N];
    for (int i = 0; i < count; i++) c[i] = v[i];
    for (int i = 1; i < count; i++) {           // ordenamiento simple
      int k = c[i];
      int j = i - 1;
      while (j >= 0 && c[j] > k) { c[j + 1] = c[j]; j--; }
      c[j + 1] = k;
    }
    return c[count / 2];
  }
};

FiltroMediana medBpm;
FiltroMediana medSpo2;

// Ultimos valores calculados (los usa publicar())
const char* g_estado = "SIN_DEDO";
bool g_tieneBpm = false;   int g_bpm = 0;
bool g_tieneSpo2 = false;  int g_spo2 = 0;
const char* g_motivo = "";                      // motivo de alarma fisiologica ("" = ninguna)
int cSpo2 = 0, cHrBajo = 0, cHrAlto = 0, cTemp = 0;   // segundos seguidos fuera de rango

unsigned long ultimoMensaje = 0;
unsigned long ultimoEnvio = 0;

// Decide si las mediciones del MAX30102 son confiables en este momento
const char* evaluarCalidad(const HrSpo2Data& h) {
  if (!h.dedo) return "SIN_DEDO";
  if (h.msConDedo < ESTABILIZACION_MS) return "ESTABILIZANDO";
  if (h.ir < IR_MIN_CALIDAD) return "SENAL_DEBIL";
  if (motionHayMovimiento()) return "MOVIMIENTO";
  return "OK";
}

// Llamar una vez por segundo. Una condicion debe mantenerse PERSISTENCIA_S segundos para activar alarm.
const char* evaluarAlarma(const HrSpo2Data& h) {
  cSpo2   = (g_tieneSpo2 && g_spo2 < SPO2_MIN_NORMAL) ? cSpo2 + 1 : 0;
  cHrBajo = (g_tieneBpm && g_bpm < HR_MIN_NORMAL)     ? cHrBajo + 1 : 0;
  cHrAlto = (g_tieneBpm && g_bpm > HR_MAX_NORMAL)     ? cHrAlto + 1 : 0;

  bool tempConfiable = h.dedo && h.msConDedo > TEMP_ESTABILIZACION_MS && tempValida();
  bool fueraTemp = tempConfiable && (tempGet() < TEMP_MIN_NORMAL || tempGet() > TEMP_MAX_NORMAL);
  cTemp = fueraTemp ? cTemp + 1 : 0;

  if (cSpo2   >= PERSISTENCIA_S) return "spo2_low";
  if (cHrAlto >= PERSISTENCIA_S) return "hr_high";
  if (cHrBajo >= PERSISTENCIA_S) return "hr_low";
  if (cTemp   >= PERSISTENCIA_S) return "temp_out";
  return "";
}

// Hora UTC de internet; 0 si el ESP32 aun no la ha sincronizado
unsigned long horaEpoch() {
  time_t t = time(nullptr);
  return (t > 1700000000) ? (unsigned long)t : 0;
}

// Solo depuración: muestra hora local (UTC-6). El JSON sigue en epoch UTC.
static void imprimirHoraLocal(uint32_t ts) {
  if (ts == 0) { Serial.println("Hora local: (sin sincronizar)"); return; }
  time_t t = (time_t)ts - 6 * 3600;
  struct tm tmInfo;
  gmtime_r(&t, &tmInfo);
  char buf[32];
  strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", &tmInfo);
  Serial.printf("Hora local: %s\n", buf);
}

// Arma el payload JSON, lo manda a la tarea de red y lo imprime en el monitor serial
void publicar(const HrSpo2Data& h) {
  bool caida = fallActivo();
  const char* motivo = caida ? "fall" : g_motivo;

  PayloadDatos d;
  d.deviceId    = DEVICE_ID;
  d.ts          = horaEpoch();
  d.tieneSpo2   = g_tieneSpo2;
  d.spo2        = (float)g_spo2;
  d.tieneHr     = g_tieneBpm;
  d.hr          = g_bpm;
  d.tieneTemp   = tempValida();
  d.tempC       = roundf(tempGet() * 10.0f) / 10.0f;      // un decimal
  d.alarm       = (motivo[0] != '\0');
  d.alarmReason = motivo;
  d.state       = g_estado;
  d.finger      = h.dedo;
  d.fall        = caida;
  d.fallG       = roundf(fallUltimoPicoG() * 10.0f) / 10.0f;
  d.rssi        = networkRssi();

  char payload[256];
  payloadConstruir(payload, sizeof(payload), d);
  networkPublicar(payload);
  Serial.println(payload);                                 // evidencia para la entrega
  imprimirHoraLocal(horaEpoch());
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  Wire.begin(PIN_SDA, PIN_SCL);
  Serial.println("biotwatch v8 (payload ArduinoJson)");

  if (!hrSpo2Init()) {
    Serial.println("ERROR: MAX30102 no encontrado");
    while (true) delay(1000);
  }
  if (!motionInit()) {
    Serial.println("ERROR: MPU6050 no encontrado");
    while (true) delay(1000);
  }
  Serial.print("MPU6050 en 0x");
  Serial.println(motionDireccion(), HEX);

  if (!tempInit()) {
    Serial.println("AVISO: DS18B20 no encontrado, se publica sin temp_c");
  }

  networkInit();                       // arranca Wi-Fi y MQTT en segundo plano
  Serial.println("Pon el dedo quieto sobre el chip, sin presionar fuerte.");
}

void loop() {
  hrSpo2Update();
  motionUpdate();
  tempUpdate();

  HrSpo2Data h = hrSpo2Get();

  // Posible caida: se avisa de inmediato, sin esperar al ciclo de un segundo
  if (fallNuevoEvento()) {
    Serial.print("!!! POSIBLE CAIDA  pico=");
    Serial.print(fallUltimoPicoG(), 1);
    Serial.println(" g");
    publicar(h);
  }

  if (!h.listo) {                      // primeros 4 s: llenando datos del SpO2
    if (millis() - ultimoMensaje >= 1000) {
      ultimoMensaje = millis();
      Serial.print("Llenando datos... ");
      Serial.print(hrSpo2Progreso());
      Serial.println("/100");
    }
    return;
  }

  if (hrSpo2NuevoCalculo()) {          // una vez por segundo
    MotionResumen m = motionTomarResumen();
    g_estado = evaluarCalidad(h);
    bool ok = (strcmp(g_estado, "OK") == 0);

    if (!ok) {                         // si deja de ser confiable, se descartan los valores guardados
      medBpm.reiniciar();
      medSpo2.reiniciar();
    } else {
      if (h.bpm >= BPM_MIN && h.bpm <= BPM_MAX) medBpm.agregar(h.bpm);
      if (h.spo2Valido && h.spo2 >= SPO2_MIN_PLAUSIBLE && h.spo2 <= 100) medSpo2.agregar(h.spo2);
    }
    g_tieneBpm  = ok && medBpm.listo();
    g_bpm       = medBpm.mediana();
    g_tieneSpo2 = ok && medSpo2.listo();
    g_spo2      = medSpo2.mediana();
    g_motivo    = evaluarAlarma(h);

    if (millis() - ultimoEnvio >= ENVIO_MS) {
      ultimoEnvio = millis();
      publicar(h);
    }

    Serial.print("IR=");
    Serial.print(h.ir);
    Serial.print("  estado=");
    Serial.print(g_estado);
    Serial.print("  BPM=");
    if (g_tieneBpm) Serial.print(g_bpm); else Serial.print("--");
    Serial.print("  SpO2=");
    if (g_tieneSpo2) Serial.print(g_spo2); else Serial.print("--");
    Serial.print("  temp=");
    if (tempValida()) Serial.print(tempGet(), 1); else Serial.print("--");
    Serial.print("  alarma=");
    Serial.print(g_motivo[0] ? g_motivo : "-");
    Serial.print("  | n=");
    Serial.print(m.muestras);
    Serial.print("  wifi=");
    Serial.print(networkWifiOk() ? 1 : 0);
    Serial.print(" mqtt=");
    Serial.println(networkMqttOk() ? 1 : 0);
  }
}