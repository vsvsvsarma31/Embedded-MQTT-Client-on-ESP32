// ============================================================
// main.cpp — ESP32 MQTT Client — Entry Point
// ============================================================
//
// Architecture:
//
//   Core 1:
//     SensorTask  → reads DHT22 every 5 s → xSensorQueue
//     MQTTPublishTask → dequeues data → publishes JSON to broker
//
//   Core 0:
//     LEDTask     → receives LED commands from xLedQueue
//     loop()      → runs on core 1 by default; handles MQTT
//                   keep-alive and WiFi reconnect
//
// MQTT Topics:
//   PUB  esp32/sensor/data         (JSON bundle, QoS 1, retain)
//   PUB  esp32/sensor/temperature  (float string, QoS 1, retain)
//   PUB  esp32/sensor/humidity     (float string, QoS 1, retain)
//   PUB  esp32/status              (online/offline, retain)
//   SUB  esp32/control/led         (ON | OFF | BLINK)
//
// ============================================================

#include <Arduino.h>
#include <ArduinoJson.h>

#include "wifi_manager.h"
#include "mqtt_client.h"
#include "sensor_task.h"
#include "led_task.h"

// ---- WiFi credentials (Wokwi simulator) -------------------
#define WIFI_SSID       "Wokwi-GUEST"
#define WIFI_PASSWORD   ""             // Wokwi open network

// ---- MQTT broker ------------------------------------------
#define MQTT_BROKER     "broker.hivemq.com"
#define MQTT_PORT       1883
#define MQTT_CLIENT_ID  "esp32-mqtt-client-001"  // must be unique per device

// ---- Button (manual publish trigger) ----------------------
#define BTN_PIN         15
#define DEBOUNCE_MS     50

// ---- Publish task configuration ---------------------------
#define PUBLISH_TASK_NAME     "MQTTPublishTask"
#define PUBLISH_TASK_STACK    4096
#define PUBLISH_TASK_PRIORITY 3
#define PUBLISH_TASK_CORE     1

// ---- Forward declarations ---------------------------------
void mqttPublishTask(void* pvParameters);
void onMQTTMessage(const char* topic, const uint8_t* payload, unsigned int length);
void IRAM_ATTR btnISR();

// ---- Button state (set in ISR, read in publish task) ------
volatile bool buttonPressed = false;
uint32_t      lastBtnTime   = 0;      // debounce timestamp

// ============================================================
// setup() — runs once on boot (core 1)
// ============================================================
void setup() {
    Serial.begin(115200);
    delay(500);   // give the serial terminal time to connect

    Serial.println();
    Serial.println("╔════════════════════════════════════════╗");
    Serial.println("║   ESP32 MQTT Client — Embedded Demo   ║");
    Serial.println("╚════════════════════════════════════════╝");
    Serial.println();

    // ── 1. Connect to WiFi ──────────────────────────────────
    if (!wifiManager.connect(WIFI_SSID, WIFI_PASSWORD)) {
        Serial.println("[main] WiFi failed — restarting in 5 s...");
        vTaskDelay(pdMS_TO_TICKS(5000));
        ESP.restart();
    }

    // ── 2. Initialise MQTT manager ──────────────────────────
    mqttManager.begin(MQTT_BROKER, MQTT_PORT, MQTT_CLIENT_ID);
    mqttManager.onMessage(onMQTTMessage);
    mqttManager.connect();

    // ── 3. Create sensor task + queue ───────────────────────
    sensorTaskInit();

    // ── 4. Create LED task + queue ──────────────────────────
    ledTaskInit();

    // ── 5. Spawn MQTT publish task ───────────────────────────
    BaseType_t rc = xTaskCreatePinnedToCore(
        mqttPublishTask,
        PUBLISH_TASK_NAME,
        PUBLISH_TASK_STACK,
        nullptr,
        PUBLISH_TASK_PRIORITY,
        nullptr,
        PUBLISH_TASK_CORE
    );

    if (rc != pdPASS) {
        Serial.println("[main] ✗ MQTTPublishTask creation failed — restarting.");
        ESP.restart();
    }

    // ── 6. Configure push button with interrupt ─────────────
    pinMode(BTN_PIN, INPUT_PULLUP);
    attachInterrupt(digitalPinToInterrupt(BTN_PIN), btnISR, FALLING);

    Serial.println();
    Serial.println("[main] ✓ All tasks running. Entering loop().");
    Serial.println("        Send \"ON\", \"OFF\", or \"BLINK\" to:");
    Serial.printf( "        %s\n\n", MQTT_TOPIC_LED_CONTROL);
}

// ============================================================
// loop() — MQTT keep-alive & WiFi watchdog (core 1)
// ============================================================
void loop() {
    // Keep the MQTT connection alive and process incoming messages
    mqttManager.loop();

    // Attempt WiFi reconnect if the link dropped
    if (!wifiManager.isConnected()) {
        wifiManager.reconnect();
    }

    delay(10);   // yield — prevents watchdog reset
}

// ============================================================
// mqttPublishTask — reads sensor queue and publishes JSON
// ============================================================
void mqttPublishTask(void* pvParameters) {
    (void)pvParameters;

    SensorData_t data;
    char jsonBuf[200];
    char valueBuf[16];

    Serial.println("[MQTTPublishTask] Started — waiting for sensor data...");

    for (;;) {
        // ── Wait for sensor data (block up to 10 s) ──────────
        if (xQueueReceive(xSensorQueue, &data, pdMS_TO_TICKS(10000)) == pdTRUE) {

            if (!mqttManager.isConnected()) {
                // MQTT will reconnect via loop(); skip this cycle
                Serial.println("[MQTTPublishTask] Not connected — skipping publish.");
                continue;
            }

            // ── Build JSON payload ────────────────────────────
            // {"temperature":25.3,"humidity":60.1,"timestamp":12345,"device":"esp32-mqtt-client-001"}
            StaticJsonDocument<200> doc;
            doc["temperature"] = serialized(String(data.temperature, 1));
            doc["humidity"]    = serialized(String(data.humidity,    1));
            doc["timestamp"]   = data.timestamp;
            doc["device"]      = MQTT_CLIENT_ID;

            size_t len = serializeJson(doc, jsonBuf, sizeof(jsonBuf));
            if (len == 0) {
                Serial.println("[MQTTPublishTask] ✗ JSON serialisation failed.");
                continue;
            }

            // ── Publish JSON bundle (retain = true) ───────────
            mqttManager.publish(MQTT_TOPIC_DATA, jsonBuf, /*retain=*/true);

            // ── Publish individual float values ───────────────
            snprintf(valueBuf, sizeof(valueBuf), "%.1f", data.temperature);
            mqttManager.publish(MQTT_TOPIC_TEMPERATURE, valueBuf, /*retain=*/true);

            snprintf(valueBuf, sizeof(valueBuf), "%.1f", data.humidity);
            mqttManager.publish(MQTT_TOPIC_HUMIDITY, valueBuf, /*retain=*/true);
        }

        // ── Manual publish on button press ───────────────────
        if (buttonPressed) {
            buttonPressed = false;
            Serial.println("[MQTTPublishTask] 🔘 Button pressed — force-publishing status.");
            String statusMsg = "Button pressed at t=" + String(millis()) + " ms";
            mqttManager.publish("esp32/button/press", statusMsg.c_str(), false);
        }
    }
}

// ============================================================
// MQTT message callback — dispatches to LED task
// ============================================================
void onMQTTMessage(const char* topic, const uint8_t* payload, unsigned int length) {
    // Extract null-terminated command string from payload
    char cmd[LED_CMD_MAXLEN] = {0};
    size_t copyLen = (length < LED_CMD_MAXLEN - 1) ? length : LED_CMD_MAXLEN - 1;
    memcpy(cmd, payload, copyLen);

    // Convert to uppercase for case-insensitive matching
    for (char* p = cmd; *p; p++) *p = toupper((unsigned char)*p);

    if (strcmp(topic, MQTT_TOPIC_LED_CONTROL) == 0) {
        // Forward command to LED task via its queue
        ledSendCommand(cmd);
    }
}

// ============================================================
// Button ISR — debounced, sets flag for publish task
// ============================================================
void IRAM_ATTR btnISR() {
    uint32_t now = millis();
    if ((now - lastBtnTime) > DEBOUNCE_MS) {
        lastBtnTime   = now;
        buttonPressed = true;
    }
}
