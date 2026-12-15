# 🌱 Agronica — Sistema de Riego Inteligente IoT

![ESP-IDF](https://img.shields.io/badge/ESP--IDF-v6.1.1-E7352C?logo=espressif&logoColor=white)
![Target](https://img.shields.io/badge/Target-ESP32--C6%20%7C%20ESP32-0ea5e9)
![Standard](https://img.shields.io/badge/ISO%2FIEC-30141%3A2024-10b981)

**Agronica** es un sistema de riego y fertirriego autónomo gobernado en el borde (*Edge*) por un microcontrolador **ESP32-C6** (compatible con **ESP32 clásico**), desarrollado en **ESP-IDF v6.1.1**. Monitorea la humedad del suelo y la intensidad lumínica mediante ADC1 para controlar una electroválvula y un dosificador electrónico, integrando un **dashboard web 100 % offline embebido en Flash**, protección determinística anti-inundación (*Fail-Closed*), telemetría operativa (**OMD**) y control de acceso autenticado (**RAID**).

> **Equipo de desarrollo:** Jhonatan Yara Lopez · Edwin Santiago Rodriguez Daza  
> **Enfoque arquitectónico:** ISO/IEC 30141:2024 (§6.3 *Business Viewpoint* y *Construction Viewpoint*).

---

## ✨ Características Principales

* **Control Automático Inteligente (`AUTO`):** riego por histéresis (`umbralHumedadMin` / `umbralHumedadMax`), pausa automática en picos de radiación solar (`evitarSolAlto`) para reducir evaporación, y activación sincronizada de fertirriego.
* **Protección Anti-Inundación (*Fail-Closed*):** ante un fallo de sonda o exceso de tiempo continuo de válvula abierta (`maxRiegoSeg`), el firmware cierra inmediatamente electroválvula y dosificador (`LOW`) y registra el incidente.
* **Supervivencia Local sin Nube (*Edge Autonomy*):** operación en modo **Wi-Fi Dual AP+STA**. Si se pierde la red principal o Internet, el equipo mantiene el control automático en campo y el respaldo local **SoftAP (`Agronica-Demo` — `http://192.168.4.1`)**.
* **Dashboard Web 100 % Offline (3 Pestañas):** embebido en la memoria Flash del MCU (`main/web/index.html`) sin dependencias externas ni CDNs:
  1. **Presentación & Pitch:** narrativa comercial, calculadora interactiva de ROI, Service Blueprint, conmutador de hardware POC vs. Real y tabla *IoT System Pattern*.
  2. **Demo Interactiva (Gemelo Digital):** simulación visual animada con escenarios rápidos y sincronización opcional con el ESP32 (`POST /api/sim`).
  3. **Datos Reales ESP32:** monitoreo ADC en vivo, control remoto de actuadores, gráfica histórica en `<canvas>`, telemetría OMD y consola HTTP/JSON.
* **Seguridad RAID:** autenticación por `Authorization: Bearer <TOKEN>` en rutas de escritura con rechazo `HTTP 401 Unauthorized` y contador persistente en NVS.
* **Telemetría OMD y Doble Partición OTA:** métricas de salud en vivo (`RSSI`, `uptime`, `freeHeap`, `sensorErrors`, `authFails`, `riegoCiclos`, `valvulaSeg`) y tabla de particiones `ota_0` / `ota_1` para Flash de 4 MB.

---

## 🏛️ Arquitectura ISO/IEC 30141:2024 (*IoT System Pattern*)

| Dominio ISO 30141 | Componentes en Agronica | Rol en el Sistema |
| :--- | :--- | :--- |
| **PED** (*Physical Entity*) | Suelo agrícola, flujo de agua, fertilizante y radiación solar. | Entidad física monitoreada y actuada. |
| **SCD** (*Sensing & Controlling*) | ESP32-C6 / ESP32, canales ADC1, salidas GPIO (LEDs POC / relés optoacoplados), Wi-Fi AP+STA. | Adquisición de datos, actuación eléctrica y enlace inalámbrico. |
| **ASD** (*Application & Service*) | Tarea FreeRTOS de control (500 ms), histéresis, pausa solar, failsafe *fail-closed* y API REST. | Lógica de negocio, seguridad operativa y servicios HTTP. |
| **OMD** (*Operation & Management*) | Métricas de salud (`RSSI`, `uptime`, `freeHeap`, errores, ciclos) y particiones `ota_0`/`ota_1`. | Observabilidad, diagnóstico preventivo y mantenibilidad. |
| **RAID** (*Resource Access & Interchange*) | Validación `Bearer Token` en escritura, respuestas `401` y persistencia NVS protegida por mutex. | Control de acceso y protección frente a comandos no autorizados. |
| **UD** (*User Domain*) | Dashboard web offline embebido en Flash y documentación de negocio. | Interfaz para agricultor, operador y evaluadores. |

---

## 📁 Estructura del Repositorio

```text
Sistema_de_riego/
├── CMakeLists.txt                  # Configuración raíz de ESP-IDF (proyecto agronica_iot)
├── partitions_two_ota.csv          # Tabla de particiones 4 MB (nvs, otadata, phy_init, ota_0, ota_1)
├── sdkconfig.defaults              # Configuración base (-Os, Flash 4 MB, Wi-Fi AP+STA, HTTP Server)
├── OPEN_DASHBOARD.url              # Acceso directo Windows a [http://192.168.4.1](http://192.168.4.1)
├── docs/
│   ├── business_case_agronica.md   # Business Case (ISO/IEC 30141 §6.3) + Construction Viewpoint
│   └── guion_pitch_agronica.md     # Guion de pitch, demo en vivo y preguntas Q&A
└── main/
    ├── CMakeLists.txt              # Registro de fuentes, headers y EMBED_FILES (web/index.html)
    ├── headers/
    │   ├── agronica.h              # Pines condicionales (ESP32-C6 / ESP32), estados y prototipos
    │   ├── dashboard.h             # Prototipos del servidor HTTP embebido
    │   └── wifi_manager.h          # Configuración Wi-Fi Dual AP+STA y getters seguros
    ├── sources/
    │   ├── main.c                  # Arranque: NVS, FreeRTOS, Wi-Fi, servidor HTTP y banner serial
    │   ├── agronica.c              # ADC oneshot, GPIO, lógica AUTO/MANUAL, failsafe, OMD y RAID
    │   ├── dashboard.c             # Servidor esp_http_server y endpoints REST
    │   └── wifi_manager.c          # Gestión concurrente STA + SoftAP (WIFI_PS_NONE)
    └── web/
        └── index.html              # Dashboard web 100 % offline embebido en Flash
```

---

## 🔌 Mapa de Pines y Conexiones

El firmware selecciona los pines automáticamente en tiempo de compilación mediante `#if CONFIG_IDF_TARGET_ESP32C6`:

| Señal | ESP32-C6 (Por defecto) | ESP32 Clásico | Modo POC (Seguro) | Implementación Real |
| :--- | :--- | :--- | :--- | :--- |
| **Humedad del Suelo** | `GPIO 0` (`ADC1_CH0`) | `GPIO 34` (`ADC1_CH6`) | Potenciómetro 10 kΩ (0–3.3 V) | Sensor capacitivo de humedad (0–3.3 V) |
| **Intensidad de Luz** | `GPIO 1` (`ADC1_CH1`) | `GPIO 35` (`ADC1_CH7`) | Fotoresistor LDR / potenciómetro | Sensor LDR / radiación (0–3.3 V) |
| **Electroválvula** | `GPIO 2` (Salida) | `GPIO 25` (Salida) | LED Rojo + resistor 220 Ω a GND | Relé optoacoplado → Electroválvula 12 V / 110 V |
| **Dosificador** | `GPIO 3` (Salida) | `GPIO 26` (Salida) | LED Azul + resistor 220 Ω a GND | Relé optoacoplado → Dosificador electrónico |

### Notas de Hardware y Seguridad Eléctrica
* En **ESP32-C6** se evitan intencionalmente `GPIO12/13` (USB nativo), `GPIO16/17` (UART consola) y `GPIO8/9/15` (*strapping*).
* En **Modo POC**, el sistema opera de forma estable incluso sin sensores conectados físicamente, permitiendo validar la lógica y los actuadores mediante los LEDs o el modo de simulación interno.
* En **Implementación Real**, los pines GPIO operan a **3.3 V**: es obligatorio emplear **relés con optoacopladores**, fuentes separadas (5 V lógica vs. 12 V/110–220 V potencia), diodos *flyback* y fusibles de protección.

---

## 🚀 Instalación, Compilación y Flasheo

### Prerrequisitos
* **ESP-IDF v6.1.1** (o superior v6.x).
* Placa **ESP32-C6** (recomendada) o **ESP32 DevKit**.
* Cable USB-C de datos y VS Code con la extensión de **Espressif ESP-IDF** (opcional).

### 1. Clonar el repositorio
```bash
git clone [https://github.com/jhonatanyara/Sistema_de_riego.git](https://github.com/jhonatanyara/Sistema_de_riego.git)
cd Sistema_de_riego
```

### 2. Configurar credenciales Wi-Fi (opcional)
Edita `main/headers/wifi_manager.h` con los datos de tu red local o hotspot **2.4 GHz (WPA2-Personal)**:

```c
#define SSID_WIFI "TU_RED_WIFI"
#define PASS_WIFI "TU_CONTRASENA"
```

### 3. Compilar y flashear (PowerShell en Windows)
```powershell
& "C:\esp\v6.1.1\esp-idf\export.ps1"
idf.py set-target esp32c6
idf.py build
idf.py -p COM9 flash monitor
```
*(Reemplaza `COM9` por el puerto serial asignado a tu placa; si usas un ESP32 clásico cambia `esp32c6` por `esp32`. Para salir del monitor serial presiona `Ctrl + ]`).*

### 4. Acceso al Dashboard
Al arrancar, el monitor serial imprime las dos rutas activas:
* **Red principal (STA):** `http://<IP_ASIGNADA_POR_DHCP>`
* **Respaldo local sin Internet (SoftAP):** conéctate a la red Wi-Fi **`Agronica-Demo`** (clave `12345678`) y abre **`http://192.168.4.1`** (o haz doble clic en `OPEN_DASHBOARD.url`).

---

## 📡 API REST Embebida

Las rutas de escritura requieren la cabecera **`Authorization: Bearer AGRONICA-2026`** (token por defecto de demostración). Sin token válido, el ESP32 responde `HTTP 401 Unauthorized` e incrementa `health.authFails`.

| Método | Endpoint | Auth | Descripción |
| :--- | :--- | :---: | :--- |
| `GET` | `/` | No | Sirve el dashboard web offline desde Flash (`main/web/index.html`). |
| `GET` | `/api/status` | No | JSON completo: sensores, actuadores, modo, umbrales, red (`network`) y salud OMD (`health`). |
| `GET` | `/data` | No | Alias compatible con la versión base de Agronica (mismo payload JSON). |
| `GET` | `/actuador?d=<dev>&s=<0\|1>` | Sí | Control manual idempotente de `valvula` o `dosificador`. |
| `POST` | `/api/settings` | Sí | Actualiza `mode`, umbrales de humedad/luz, `evitarSolAlto`, `fertirriego` y `maxRiegoSeg`. |
| `POST` | `/api/sim` | Sí | Activa/desactiva simulación dentro del MCU (`simMode`, `simHumedad`, `simLuz`, `simFault`). |

---

## 🗺️ Documentación y Hoja de Ruta (Escala 10×)

* **Caso de Negocio y Arquitectura:** [`docs/business_case_agronica.md`](docs/business_case_agronica.md) — modelo híbrido (*Kit Retrofit* de pago único + suscripción opcional para gestión remota multi-zona), brechas honestas y trazabilidad de requisitos.
* **Guion de Sustentación y Demo:** [`docs/guion_pitch_agronica.md`](docs/guion_pitch_agronica.md) — flujo de pruebas en vivo (sequía, pausa solar, *fail-closed*, RAID 401 vs. 200 y SoftAP).
* **Evolución de Conectividad en Campo:**
  * **Fincas medianas / invernaderos multi-lote:** malla **Thread (IEEE 802.15.4)** nativa del ESP32-C6 + **CoAP/CBOR/DTLS** con *OpenThread Border Router*.
  * **Lotes remotos (1–10+ km):** enlace **LoRa / LoRaWAN (915 MHz)** con payloads **CBOR** y puente **MQTTS** + **InfluxDB/Grafana** para historial agronómico y alertas.

---

## 📄 Licencia

Proyecto académico y de código abierto con fines educativos y de prototipado IoT. Úsalo bajo tu propia responsabilidad y respeta siempre las normas de aislamiento eléctrico al conectar cargas de potencia.
