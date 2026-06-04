# ESP32 MQTT Client

![Platform](https://img.shields.io/badge/Platform-ESP32-red)
![Framework](https://img.shields.io/badge/Framework-Arduino%2FFreeRTOS-blue)
![Simulator](https://img.shields.io/badge/Simulator-Wokwi-green)
![Protocol](https://img.shields.io/badge/Protocol-MQTT-orange)
![License](https://img.shields.io/badge/License-MIT-yellow)

A portfolio-grade embedded firmware project demonstrating a fully asynchronous, multi-task MQTT telemetry client running on an **ESP32** under **FreeRTOS**. The system reads a **DHT22** temperature/humidity sensor, publishes JSON payloads to a public MQTT broker via WiFi, and responds to remote LED control commands — all without any blocking code in the main loop.

---

## Overview

| Feature | Detail |
|---|---|
| **MCU** | ESP32 DevKit V1 (dual-core Xtensa LX6 @ 240 MHz) |
| **RTOS** | FreeRTOS (shipped with ESP-IDF / Arduino Core) |
| **Protocol** | MQTT v3.1.1 via PubSubClient |
| **Broker** | HiveMQ public broker (`broker.hivemq.com:1883`) |
| **Sensor** | DHT22 — temperature & humidity |
| **Simulator** | Wokwi online ESP32 simulator |
| **Build system** | PlatformIO |

---

## Architecture

```
                          ┌─────────────┐
                          │  DHT22      │
                          │  Sensor     │
                          └──────┬──────┘
                                 │ GPIO4 (5 s interval)
                          ┌──────▼──────┐
              Core 1 →    │ SensorTask  │
                          │ (Priority 2)│
                          └──────┬──────┘
                                 │ xSensorQueue (FreeRTOS)
                          ┌──────▼──────────┐
              Core 1 →    │ MQTTPublishTask  │
                          │ (Priority 3)    │
                          └──────┬──────────┘
                                 │ WiFi / TCP
                          ┌──────▼──────┐
                          │  HiveMQ     │
                          │  Broker     │
                          └──────┬──────┘
                                 │ esp32/control/led
                          ┌──────▼──────────┐
              Core 0 →    │ MQTT Callback   │
                          │ → xLedQueue     │
                          └──────┬──────────┘
                                 │
                          ┌──────▼──────┐
              Core 0 →    │  LEDTask    │
                          │ (Priority 1)│
                          └──────┬──────┘
                                 │ GPIO2
                          ┌──────▼──────┐
                          │  LED        │
                          └─────────────┘
```

---

## MQTT Topic Structure

| Topic | Direction | QoS | Retain | Payload |
|---|---|---|---|---|
| `esp32/sensor/data` | Publish | 1 | ✓ | `{"temperature":25.3,"humidity":60.1,"timestamp":12345,"device":"..."}` |
| `esp32/sensor/temperature` | Publish | 1 | ✓ | `"25.3"` (°C string) |
| `esp32/sensor/humidity` | Publish | 1 | ✓ | `"60.1"` (% string) |
| `esp32/control/led` | Subscribe | 1 | — | `ON` \| `OFF` \| `BLINK` |
| `esp32/status` | Publish | 1 | ✓ | `online` / `offline` (LWT) |
| `esp32/button/press` | Publish | 0 | — | `"Button pressed at t=... ms"` |

---

## FreeRTOS Task Table

| Task | Core | Priority | Stack | Purpose |
|---|---|---|---|---|
| `SensorTask` | 1 | 2 | 2048 words | Reads DHT22 every 5 s, posts to `xSensorQueue` |
| `MQTTPublishTask` | 1 | 3 | 4096 words | Dequeues sensor data, publishes JSON to broker |
| `LEDTask` | 0 | 1 | 1536 words | Receives LED commands from `xLedQueue`, drives GPIO2 |
| `loop()` (Arduino) | 1 | 1 | 8192 words | MQTT keep-alive pump + WiFi reconnect watchdog |

> **Core allocation rationale:** Sensor reading and MQTT publishing are pinned to Core 1 (the application core). The LED output task runs on Core 0 (the protocol core) to ensure LED response latency is not affected by WiFi/TCP activity on Core 1.

---

## QoS Levels Explained

MQTT defines three Quality of Service levels that control message delivery guarantees:

| Level | Name | Delivery | Overhead | Use Case |
|---|---|---|---|---|
| **QoS 0** | At most once | Fire and forget — no acknowledgement | Lowest | Frequent telemetry where a lost packet is acceptable |
| **QoS 1** | At least once | Broker **acknowledges** receipt; sender retries until ACK | Medium | Sensor data, control commands — this project uses QoS 1 |
| **QoS 2** | Exactly once | Four-way handshake ensures exactly one delivery | Highest | Financial transactions, critical actuator commands |

This project uses **QoS 1** for sensor publications and LED control subscriptions — an appropriate trade-off between reliability and overhead for IoT telemetry.

### Retain Flag
Setting `retain = true` instructs the broker to store the **last published value** for a topic. Any new subscriber instantly receives the last known value without waiting for the next publish cycle. This project retains all sensor data topics and the `esp32/status` topic.

### Last Will and Testament (LWT)
Configured during `connect()`: if the ESP32 disconnects ungracefully (e.g., power loss), the broker automatically publishes `"offline"` to `esp32/status` with the retain flag, alerting any monitoring clients.

---

## WiFi Reconnect Logic

The `WiFiManager` uses an **exponential backoff** strategy:

```
backoff_ms = RETRY_DELAY_MS × 2^min(attempt_count, 5)
           = 500 × 2^n  (capped at 500 × 32 = 16,000 ms)
```

1. `connect()` — called once at boot; blocks for up to `10 × 500 ms = 5 s`.
2. `reconnect()` — called every `loop()` iteration; **non-blocking** (returns immediately if backoff has not elapsed).
3. On reconnection, `MQTTManager.loop()` detects the restored WiFi and automatically reconnects to the broker.

---

## How to Run in Wokwi

### Step 1 — Open Wokwi
Navigate to [https://wokwi.com](https://wokwi.com) and sign in (free account).

### Step 2 — Create a new project
1. Click **New Project** → select **ESP32**.
2. In the editor that opens, click the **+** icon (Add file) and upload or paste:
   - `diagram.json` → replaces the default wiring diagram.
   - `platformio.ini` → placed in the project root.
   - All `src/*.cpp` and `src/*.h` files.

   Alternatively, if you have a `wokwi.toml` (PlatformIO integration), push to GitHub and link via [https://wokwi.com/projects/new/esp32](https://wokwi.com/projects/new/esp32).

### Step 3 — Start the simulation
Click the green **▶ Play** button. Wokwi compiles and flashes the firmware automatically.

### Step 4 — Serial Monitor output
Open the **Serial Monitor** tab at the bottom. You should see:

```
╔════════════════════════════════════════╗
║   ESP32 MQTT Client — Embedded Demo   ║
╚════════════════════════════════════════╝

==========================================
 WiFiManager: Starting connection attempt
==========================================
 SSID: Wokwi-GUEST
 [ 1/10] Connecting.
 ✓ WiFi connected successfully!
   IP Address : 10.0.0.2
   Signal     : -60 dBm
==========================================
[MQTTManager] Initialised.
  Broker : broker.hivemq.com:1883
  Client : esp32-mqtt-client-001
[MQTTManager] Connecting to broker (attempt 1/5)...
[MQTTManager] ✓ Connected to broker!
[MQTTManager] ↑ PUB [esp32/status] online
[MQTTManager] ↓ SUB [esp32/control/led] QoS=1
[SensorTask] DHT22 initialised on GPIO4
[SensorTask] Sensor warm-up complete — starting read loop.
[SensorTask] 🌡  Temp=25.5°C  Hum=60.0%  t=7234 ms
[MQTTPublishTask] ↑ PUB [esp32/sensor/data] {"temperature":"25.5","humidity":"60.0",...}
```

---

## How to Test with MQTT Explorer

[MQTT Explorer](http://mqtt-explorer.com/) is a free cross-platform GUI client for browsing MQTT topics.

### Connection
| Field | Value |
|---|---|
| Host | `broker.hivemq.com` |
| Port | `1883` |
| Protocol | `mqtt://` |
| Client ID | any unique string |

### Observing telemetry
1. Connect — you will immediately see retained values under `esp32/sensor/`.
2. Click `esp32/sensor/data` to view the JSON payload in real time.
3. The tree updates every 5 seconds as new readings arrive.

### Sending LED commands
1. In MQTT Explorer, click **Publish**.
2. Topic: `esp32/control/led`
3. Payload: `ON`, `OFF`, or `BLINK`
4. QoS: 1 → click **Publish**.
5. Watch the Serial Monitor and the simulated LED on Wokwi respond.

---

## Real-World Applications

| Domain | Use Case |
|---|---|
| **Smart Home** | Thermostat reporting temperature/humidity; voice-assistant-controlled lighting |
| **Industrial IoT** | Predictive maintenance — vibration, temperature, pressure sensors reporting to SCADA |
| **Agricultural Tech** | Remote field sensors reporting soil moisture and ambient conditions to a cloud dashboard |
| **Automotive Telemetry** | In-vehicle sensor nodes publishing CAN-bus data via LTE to a fleet management broker |
| **Healthcare** | Patient environment monitoring (room temperature, humidity) with alert thresholds |
| **Energy Management** | Smart meter nodes publishing power consumption data to a utility MQTT backbone |

---

## Project Structure

```
ESP32-MQTT/
├── src/
│   ├── main.cpp              ← Entry point; task creation, loop, ISR
│   ├── wifi_manager.h        ← WiFiManager class declaration
│   ├── wifi_manager.cpp      ← Connect, reconnect, exponential backoff
│   ├── mqtt_client.h         ← MQTTManager class declaration + topic #defines
│   ├── mqtt_client.cpp       ← PubSubClient wrapper, LWT, retain publish
│   ├── sensor_task.h         ← SensorData_t struct, task constants, queue handle
│   ├── sensor_task.cpp       ← DHT22 read loop, NaN validation, queue post
│   ├── led_task.h            ← LED task constants, ledSendCommand API
│   └── led_task.cpp          ← ON/OFF/BLINK dispatch, GPIO control
├── platformio.ini            ← PlatformIO build configuration
├── diagram.json              ← Wokwi circuit (ESP32 + DHT22 + LED + button)
└── README.md                 ← This file
```

---

## License

```
MIT License

Copyright (c) 2024

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```
