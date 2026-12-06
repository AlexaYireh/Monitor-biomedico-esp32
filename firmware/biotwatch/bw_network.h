// network.h
// Modulo de red: Wi-Fi y MQTT en una tarea propia (no bloquea los sensores)
#pragma once
#include <Arduino.h>
#include <WiFi.h>

void networkInit();                      // arranca la tarea de red
void networkPublicar(const char* json);  // deja el ultimo mensaje listo para enviar
bool networkWifiOk();
bool networkMqttOk();
int networkRssi();                       // intensidad de senal Wi-Fi en dBm