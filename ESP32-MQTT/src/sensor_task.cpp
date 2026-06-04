// ============================================================
// sensor_task.cpp — FreeRTOS DHT22 Sensor Reading Task
// ============================================================
#include "sensor_task.h"
#include <DHT.h>

// ---- Global queue handle ----------------------------------
QueueHandle_t xSensorQueue = nullptr;

// ---- Module-private DHT driver ----------------------------
static DHT dht(DHT_PIN, DHT22);

// ---- Public API -------------------------------------------

void sensorTaskInit() {
    // Create the inter-task queue before starting the task
    xSensorQueue = xQueueCreate(SENSOR_QUEUE_SIZE, sizeof(SensorData_t));

    if (xSensorQueue == nullptr) {
        Serial.println("[SensorTask] ✗ Failed to create queue — halting.");
        while (true) vTaskDelay(portMAX_DELAY);
    }

    // Initialise the DHT peripheral
    dht.begin();
    Serial.printf("[SensorTask] DHT22 initialised on GPIO%d\n", DHT_PIN);

    // Spawn the FreeRTOS task
    BaseType_t result = xTaskCreatePinnedToCore(
        sensorTask,            // Task function
        SENSOR_TASK_NAME,      // Debug name
        SENSOR_TASK_STACK,     // Stack depth (words)
        nullptr,               // pvParameters
        SENSOR_TASK_PRIORITY,  // Priority
        nullptr,               // Task handle (not needed)
        SENSOR_TASK_CORE       // Core affinity
    );

    if (result != pdPASS) {
        Serial.println("[SensorTask] ✗ Task creation failed — halting.");
        while (true) vTaskDelay(portMAX_DELAY);
    }

    Serial.printf("[SensorTask] Task created on core %d, priority %d\n",
                  SENSOR_TASK_CORE, SENSOR_TASK_PRIORITY);
}

// ---- Task Implementation ----------------------------------

void sensorTask(void* pvParameters) {
    (void)pvParameters;  // suppress unused-parameter warning

    // DHT22 needs ~2 s to stabilise after power-on
    vTaskDelay(pdMS_TO_TICKS(2000));
    Serial.println("[SensorTask] Sensor warm-up complete — starting read loop.");

    SensorData_t reading;
    uint8_t errorCount = 0;

    for (;;) {
        // ── Read sensor ──────────────────────────────────────
        float temp = dht.readTemperature();   // Celsius
        float hum  = dht.readHumidity();

        // Validate — DHT.h returns NaN on read failure
        if (isnan(temp) || isnan(hum)) {
            errorCount++;
            Serial.printf("[SensorTask] ✗ Read failed (errors: %d)\n", errorCount);

            // After 3 consecutive errors, log a warning but keep running
            if (errorCount >= 3) {
                Serial.println("[SensorTask] ⚠ Multiple consecutive sensor errors.");
                errorCount = 0;
            }
        } else {
            errorCount = 0;  // reset on success

            reading.temperature = temp;
            reading.humidity    = hum;
            reading.timestamp   = millis();

            Serial.printf("[SensorTask] 🌡  Temp=%.1f°C  Hum=%.1f%%  t=%lu ms\n",
                          reading.temperature, reading.humidity, reading.timestamp);

            // Post to queue — don't block if full (0 tick timeout)
            // A full queue means the publish task is slow; we drop the oldest
            if (xQueueSend(xSensorQueue, &reading, 0) != pdTRUE) {
                Serial.println("[SensorTask] ⚠ Queue full — reading dropped.");
            }
        }

        // ── Sleep until next reading cycle ───────────────────
        vTaskDelay(pdMS_TO_TICKS(SENSOR_PERIOD_MS));
    }
}
