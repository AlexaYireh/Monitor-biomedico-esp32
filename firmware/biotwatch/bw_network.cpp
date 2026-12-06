// network.cpp
#include "bw_network.h"
#include <WiFi.h>
#include <Arduino.h>
#include <PubSubClient.h>
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "secrets.h"

static WiFiClient wifiClient;
static PubSubClient mqtt(wifiClient);
static char topico[96];

static SemaphoreHandle_t mutex;          // protege el mensaje pendiente
static char pendiente[256];
static bool hayPendiente = false;

// Tarea que corre en el nucleo 0: mantiene Wi-Fi y MQTT y envia el mensaje pendiente
static void tareaRed(void* parametro) {
  unsigned long ultimoIntentoWifi = 0;
  unsigned long ultimoIntentoMqtt = 0;

  for (;;) {
    if (WiFi.status() != WL_CONNECTED) {
      if (ultimoIntentoWifi == 0 || millis() - ultimoIntentoWifi > 10000) {
        ultimoIntentoWifi = millis();
        Serial.println("[red] conectando a Wi-Fi...");
        WiFi.disconnect();
        WiFi.begin(WIFI_SSID, WIFI_PASS);
      }
    } else if (!mqtt.connected()) {
      if (ultimoIntentoMqtt == 0 || millis() - ultimoIntentoMqtt > 5000) {
        ultimoIntentoMqtt = millis();
        // El ID de cliente debe ser unico: si dos clientes usan el mismo, el broker desconecta a uno
        String id = "biotwatch-" + String((uint32_t)ESP.getEfuseMac(), HEX);
        if (mqtt.connect(id.c_str())) {
          Serial.println("[red] MQTT conectado");
        } else {
          Serial.print("[red] MQTT fallo, estado=");
          Serial.println(mqtt.state());
        }
      }
    } else {
      mqtt.loop();                       // mantiene viva la conexion con el broker

      char copia[256];
      bool enviar = false;
      xSemaphoreTake(mutex, portMAX_DELAY);
      if (hayPendiente) {
        strcpy(copia, pendiente);
        hayPendiente = false;
        enviar = true;
      }
      xSemaphoreGive(mutex);

      if (enviar && !mqtt.publish(topico, copia)) {
        Serial.println("[red] ERROR al publicar");
      }
    }
    vTaskDelay(pdMS_TO_TICKS(20));
  }
}

void networkInit() {
  mutex = xSemaphoreCreateMutex();
  snprintf(topico, sizeof(topico), "reto2026/%s/data", EQUIPO);
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  configTime(0, 0, "pool.ntp.org", "time.google.com");   // hora UTC de internet para el campo ts
  mqtt.setServer(MQTT_BROKER, MQTT_PORT);
  mqtt.setBufferSize(512);
  mqtt.setSocketTimeout(3);              // no esperar mas de 3 s al broker
  xTaskCreatePinnedToCore(tareaRed, "red", 8192, nullptr, 1, nullptr, 0);
}

void networkPublicar(const char* json) {
  xSemaphoreTake(mutex, portMAX_DELAY);
  strncpy(pendiente, json, sizeof(pendiente) - 1);
  pendiente[sizeof(pendiente) - 1] = '\0';
  hayPendiente = true;                   // si habia uno sin enviar, se reemplaza por el mas nuevo
  xSemaphoreGive(mutex);
}

bool networkWifiOk() {
  return WiFi.status() == WL_CONNECTED;
}

bool networkMqttOk() {
  return mqtt.connected();
}

int networkRssi() {
  return WiFi.RSSI();
}