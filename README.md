# Embedded-MQTT-Client-on-ESP32

## Overview

Embedded MQTT Client on ESP32 is a PlatformIO firmware project for an ESP32 DevKit V1. It demonstrates an Arduino-based FreeRTOS application that reads DHT22 temperature and humidity data, publishes telemetry to an MQTT broker, and receives MQTT commands to control an LED.

The repository is organized around the `ESP32-MQTT` firmware project. It includes source modules for WiFi connection management, MQTT communication, sensor polling, LED command handling, and a Wokwi circuit diagram for simulation.

## Features

- ESP32 firmware built with PlatformIO and the Arduino framework.
- FreeRTOS task model with sensor, MQTT publishing, and LED control responsibilities split across modules.
- DHT22 temperature and humidity sampling every 5 seconds.
- MQTT telemetry publishing to HiveMQ public broker topics.
- JSON telemetry payloads using ArduinoJson.
- Retained MQTT publications for latest sensor and device status values.
- Last Will and Testament status message for unexpected MQTT disconnects.
- MQTT subscription for remote LED commands: `ON`, `OFF`, and `BLINK`.
- Push-button interrupt that publishes a manual button press message.
- Non-blocking WiFi reconnect flow with exponential backoff.
- Wokwi simulation circuit with ESP32, DHT22, LED, resistor, and push button.

## Technology Stack

- Hardware target: ESP32 DevKit V1
- Framework: Arduino for ESP32
- Runtime: FreeRTOS, included with the ESP32 Arduino core
- Build system: PlatformIO
- MQTT client: PubSubClient
- JSON serialization: ArduinoJson
- Sensor library: Adafruit DHT sensor library
- Simulation: Wokwi
- Language: C++

## Installation

### Prerequisites

Install the following tools before building the firmware:

- Visual Studio Code
- PlatformIO IDE extension, or PlatformIO Core CLI
- USB driver for your ESP32 board, if flashing real hardware
- Optional: Wokwi account for browser-based simulation

### Clone the Repository

```bash
git clone https://github.com/vsvsvsarma31/Embedded-MQTT-Client-on-ESP32.git
cd Embedded-MQTT-Client-on-ESP32/ESP32-MQTT
```

### Install Dependencies

PlatformIO installs the configured libraries automatically from `platformio.ini`:

```bash
pio pkg install
```

### Build

```bash
pio run
```

### Upload to ESP32

Connect the ESP32 board over USB, then run:

```bash
pio run --target upload
```

### Open Serial Monitor

```bash
pio device monitor --baud 115200
```

## Usage

### Run in Wokwi

1. Open Wokwi and create an ESP32 project.
2. Use `ESP32-MQTT/diagram.json` as the circuit definition.
3. Add `ESP32-MQTT/platformio.ini`.
4. Add all files from `ESP32-MQTT/src`.
5. Start the simulation and open the serial monitor.

The firmware connects to the Wokwi WiFi network, connects to the MQTT broker, starts FreeRTOS tasks, and publishes sensor telemetry.

### Observe MQTT Telemetry

Use an MQTT client such as MQTT Explorer:

- Host: `broker.hivemq.com`
- Port: `1883`
- Protocol: MQTT
- Client ID: any unique value

Subscribe to or inspect these topics:

```text
esp32/sensor/data
esp32/sensor/temperature
esp32/sensor/humidity
esp32/status
esp32/button/press
```

Example JSON payload on `esp32/sensor/data`:

```json
{
  "temperature": "25.5",
  "humidity": "60.0",
  "timestamp": 7234,
  "device": "esp32-mqtt-client-001"
}
```

### Control the LED

Publish one of the following payloads to `esp32/control/led`:

```text
ON
OFF
BLINK
```

The MQTT callback forwards the command to the LED task through a FreeRTOS queue. The LED task then updates GPIO2.

## Project Structure

```text
.
├── README.md
└── ESP32-MQTT/
    ├── README.md
    ├── diagram.json
    ├── platformio.ini
    └── src/
        ├── led_task.cpp
        ├── led_task.h
        ├── main.cpp
        ├── mqtt_client.cpp
        ├── mqtt_client.h
        ├── sensor_task.cpp
        ├── sensor_task.h
        ├── wifi_manager.cpp
        └── wifi_manager.h
```

### Key Files

- `ESP32-MQTT/platformio.ini`: PlatformIO environment for `esp32dev`, Arduino framework, serial monitor speed, build flags, and library dependencies.
- `ESP32-MQTT/diagram.json`: Wokwi wiring for ESP32, DHT22, LED, resistors, and push button.
- `ESP32-MQTT/src/main.cpp`: Application entry point, WiFi/MQTT initialization, task creation, MQTT callback, button ISR, and main loop.
- `ESP32-MQTT/src/wifi_manager.*`: WiFi connect and reconnect helper.
- `ESP32-MQTT/src/mqtt_client.*`: MQTT manager wrapper around PubSubClient.
- `ESP32-MQTT/src/sensor_task.*`: DHT22 sensor task and sensor data queue.
- `ESP32-MQTT/src/led_task.*`: LED command queue and LED output task.

## Configuration

The project does not currently use environment variables. Runtime configuration is defined in source constants.

### WiFi

In `ESP32-MQTT/src/main.cpp`:

```cpp
#define WIFI_SSID       "Wokwi-GUEST"
#define WIFI_PASSWORD   ""
```

The current values are suitable for Wokwi simulation. For real hardware, replace them with your local WiFi SSID and password before building.

### MQTT

In `ESP32-MQTT/src/main.cpp`:

```cpp
#define MQTT_BROKER     "broker.hivemq.com"
#define MQTT_PORT       1883
#define MQTT_CLIENT_ID  "esp32-mqtt-client-001"
```

The MQTT client ID should be unique if multiple devices connect to the same broker.

### GPIO Pins

- DHT22 data pin: GPIO4
- LED pin: GPIO2
- Push button pin: GPIO15

## MQTT API Documentation

### Published Topics

| Topic | Payload | Retain | Purpose |
| --- | --- | --- | --- |
| `esp32/sensor/data` | JSON object | Yes | Combined temperature, humidity, timestamp, and device ID |
| `esp32/sensor/temperature` | Temperature string | Yes | Latest temperature in Celsius |
| `esp32/sensor/humidity` | Humidity string | Yes | Latest relative humidity percentage |
| `esp32/status` | `online` or `offline` | Yes | Device availability status and MQTT LWT |
| `esp32/button/press` | Button press status string | No | Manual publish event from GPIO15 interrupt |

### Subscribed Topics

| Topic | Payload | Purpose |
| --- | --- | --- |
| `esp32/control/led` | `ON`, `OFF`, or `BLINK` | Controls the LED connected to GPIO2 |

### Firmware Module APIs

- `WiFiManager::connect(ssid, password)`: Starts the WiFi station connection flow.
- `WiFiManager::reconnect()`: Attempts reconnect using backoff when WiFi is disconnected.
- `MQTTManager::begin(broker, port, clientId)`: Configures MQTT broker details.
- `MQTTManager::connect()`: Connects to the broker, publishes online status, and subscribes to LED control.
- `MQTTManager::publish(topic, payload, retain)`: Publishes MQTT payloads.
- `sensorTaskInit()`: Creates the sensor queue and starts the DHT22 task.
- `ledTaskInit()`: Creates the LED command queue and starts the LED task.
- `ledSendCommand(command)`: Sends an LED command to the LED task queue.

## Contributing

Contributions are welcome. To contribute:

1. Fork the repository.
2. Create a feature branch.
3. Make focused changes.
4. Build the PlatformIO project with `pio run`.
5. Test on Wokwi or real ESP32 hardware when possible.
6. Open a pull request with a clear description of the change.

Please avoid committing WiFi passwords, broker credentials, private keys, or other secrets.

## License

This project currently includes an MIT License section in `ESP32-MQTT/README.md`, but there is no separate `LICENSE` file in the repository root. If this project is intended to be MIT licensed, add a root-level `LICENSE` file containing the full MIT License text.
