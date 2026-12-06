# BIOTWATCH: Monitor-biomedico-esp32

Prototipo académico de un dispositivo de muñeca basado en ESP32 que mide frecuencia cardiaca, saturación de oxígeno (SpO2) y temperatura de la piel, detecta caídas y envía los datos por Wi-Fi mediante MQTT a una base de datos y un dashboard.

**No es un dispositivo médico.** Los valores no están calibrados ni validados clínicamente y los umbrales de alarma son de prototipo.

Proyecto de la materia Implementación del Internet de las Cosas, Tecnológico de Monterrey (ITESM CEM), grupo 503.

## Equipo de trabajo

Internet of Thinkers

| Integrante | Rol |
|---|---|
| Alexandra Yireh Chávez Rivas | Hardware, firmware y conectividad del dispositivo |
| Karen Guadalupe Ortiz Mendoza | Base de datos, Node-RED y visualización |

## Variables medidas

- Frecuencia cardiaca (MAX30102)
- Saturación de oxígeno, SpO2 (MAX30102)
- Temperatura de la piel (DS18B20)
- Detección de caídas (MPU-6050)

## Arquitectura

```
Fuente          Sensores: MAX30102, MPU-6050, DS18B20
Información     ESP32: lee, filtra, empaqueta (JSON) y transmite
Procesamiento   Broker MQTT, Node-RED y base de datos (MariaDB)
Visualización   Dashboard con indicadores y alarmas
```

### Render

<img width="742" height="406" alt="image" src="https://github.com/user-attachments/assets/267c6e2e-a50d-4474-9c58-2b50474831e0" />

### Diagramas

| Diagrama | Archivo |
|---|---|
| Diagrama de conexiones | [conexiones_biotwatch.png](docs/imagenes/conexiones_biotwatch.png) |
| Vista protoboard | [vista_protoboard_biotwatch.png](docs/imagenes/vista_protoboard_biotwatch.png) |
| Vista esquemático | [esquematico_biotwatch.png](docs/imagenes/esquematico_biotwatch.png) |
| Vista PCB (propuesta de diseño futuro) | [vista_pcb_biotwatch.png](docs/imagenes/vista_pcb_biotwatch.png) |

## Hardware

| Componente | Función | Conexión con el ESP32 |
|---|---|---|
| ESP32 DevKitC 38 pines | Microcontrolador y Wi-Fi | |
| MAX30102 | Frecuencia cardiaca y SpO2 | I2C, dirección 0x57: SDA GPIO21, SCL GPIO22 |
| MPU-6050 | Acelerómetro para detección de caídas | I2C, dirección 0x68: SDA GPIO21, SCL GPIO22 |
| DS18B20 | Temperatura de la piel | 1-Wire en GPIO4, con resistencia de 4.7 kΩ a 3V3 |
| Batería LiPo 3.7 V 1000 mAh | Alimentación | Módulo HW-373 (TP4056), interruptor y elevador MT3608 a 5 V hacia VIN |

Los sensores trabajan a 3.3 V. No conectes el USB del ESP32 y la batería al mismo tiempo.

## Estructura del repositorio

```
firmware/biotwatch/      Código del ESP32 (biotwatch.ino y módulos)
docs/                    Reporte final y diagramas
docs/imagenes/           Diagramas de conexiones, protoboard, esquemático y PCB
docs/entregas-previas/   Entregas de las etapas 2 y 3
```

Documentos:

- [Reporte final](docs/BIOTWATCH_Reporte_Final.pdf)
- [Parte 2](docs/entregas-previas/CIERRE_Etapa_2_RETO.pdf)
- [Parte 3](docs/entregas-previas/CIERRE_Etapa3.pdf)

## Firmware

Módulos del sketch (`firmware/biotwatch/`):

| Archivo | Función |
|---|---|
| `biotwatch.ino` | Programa principal |
| `hr_spo2.*` | Frecuencia cardiaca y SpO2 |
| `motion.*` | Detección de movimiento |
| `fall.*` | Detección de caídas en dos fases (caída libre e impacto) |
| `bw_temp.*` | Temperatura (DS18B20) |
| `bw_network.*` | Wi-Fi, hora por NTP y MQTT |
| `payload.*` | Construcción del mensaje JSON |
| `secrets.example.h` | Plantilla de credenciales |

### Cómo cargarlo

1. Instala el Arduino IDE y el paquete de placas **ESP32**.
2. Instala las librerías que usa el sketch. Revisa las líneas `#include` de `biotwatch.ino` y los demás archivos; entre ellas están ArduinoJson y PubSubClient.
3. Copia `secrets.example.h` y renombra la copia como `secrets.h` en la misma carpeta.
4. Edita `secrets.h` con el nombre y la contraseña de tu red Wi-Fi, el nombre del equipo y el identificador del dispositivo. Este archivo está en `.gitignore` y no se sube al repositorio. **Nunca subas tus credenciales.**
5. Selecciona tu placa ESP32, compila y carga.
6. Abre el monitor serial y verifica que el ESP32 se conecte al Wi-Fi y publique.

## Comunicación MQTT

| Elemento | Valor |
|---|---|
| Broker | broker.hivemq.com, puerto 1883 (público, solo para pruebas, sin autenticación ni TLS) |
| Tema de publicación | `reto2026/equipo7_gpo503/data` |
| QoS | 0 |
| Frecuencia | Un mensaje cada 1.5 s; las caídas se publican de inmediato |

Ejemplo de mensaje:

```json
{"device_id":"biotwatch-01","ts":1795537627,"spo2":95,"hr":92,"temp_c":26,"alarm":false,"alarm_reason":"","state":"OK","finger":true,"fall":false,"rssi":-62}
```

| Campo | Descripción |
|---|---|
| `device_id` | Identificador del dispositivo |
| `ts` | Marca de tiempo en epoch UTC (vale 0 antes de sincronizar con NTP) |
| `spo2` | Saturación de oxígeno en % |
| `hr` | Frecuencia cardiaca en lpm |
| `temp_c` | Temperatura de la piel en °C |
| `alarm`, `alarm_reason` | Alarma activa y su motivo: `spo2_low`, `hr_low`, `hr_high`, `temp_out` o `fall` |
| `state` | Calidad de la señal: OK, SIN_DEDO, ESTABILIZANDO, SENAL_DEBIL o MOVIMIENTO |
| `finger` | Indica si hay contacto con el sensor |
| `fall`, `fall_g` | Caída detectada y aceleración pico (el sensor satura en ±8 g) |
| `rssi` | Intensidad de la señal Wi-Fi en dBm |

`spo2` y `temp_c` pueden llegar sin punto decimal, por lo que al consumirlos conviene convertirlos a decimal.

## Alarmas del dispositivo

Umbrales de prototipo (no clínicos), con persistencia de 10 s:

| Variable | Rango normal |
|---|---|
| SpO2 | 95 a 100 % |
| Frecuencia cardiaca | 60 a 100 lpm |
| Temperatura de la piel | 28.0 a 37.0 °C |
| Caída | Alarma al detectarla |

## Resultados de las pruebas

- Frecuencia cardiaca contra conteo manual: error promedio de 1.3 lpm.
- Funcionamiento con batería durante 10 minutos, sin reinicios ni calentamiento.
- Detección de caída: 3 detecciones en 3 pruebas desde 30 cm de altura.

El detalle está en el reporte final.

## Limitaciones y trabajo a futuro

- Diseño de PCB y carcasa a la medida (el prototipo usa placa perforada y carcasa de cartón).
- Broker propio con autenticación y TLS.
- Medición de la autonomía completa de la batería e indicador de nivel de batería.
- Niveles de severidad en las alarmas y alarma por pérdida de conexión.
- Calibración y validación contra un equipo de referencia.
