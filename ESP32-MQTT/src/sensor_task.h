// ============================================================
// sensor_task.h — FreeRTOS DHT22 Sensor Reading Task
// ============================================================
// Reads temperature and humidity from a DHT22 sensor every
// SENSOR_PERIOD_MS and posts results to a FreeRTOS queue
// for consumption by the MQTT publish task.
// ============================================================
#pragma once

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

// ---- Task configuration constants -------------------------
#define SENSOR_TASK_NAME     "SensorTask"
#define SENSOR_TASK_STACK    2048          ///< Stack in words (not bytes)
#define SENSOR_TASK_PRIORITY 2             ///< Mid-range priority
#define SENSOR_TASK_CORE     1             ///< Pin to core 1 (app core)

#define DHT_PIN              4             ///< GPIO connected to DHT22 DATA pin
#define SENSOR_PERIOD_MS     5000          ///< Publish interval (ms)
#define SENSOR_QUEUE_SIZE    5             ///< Max queued readings

// ---- Sensor data structure --------------------------------
/**
 * @brief Carries a single sensor snapshot.
 *
 * Posted to xSensorQueue by SensorTask;
 * received by MQTTPublishTask in main.cpp.
 */
typedef struct {
    float    temperature;  ///< Degrees Celsius
    float    humidity;     ///< Relative humidity %
    uint32_t timestamp;    ///< millis() at time of reading
} SensorData_t;

// ---- Queue handle (shared across translation units) -------
extern QueueHandle_t xSensorQueue;

// ---- Public API -------------------------------------------

/**
 * @brief Create the SensorTask and the sensor data queue.
 *
 * Call once from setup() before the FreeRTOS scheduler starts
 * (or from within another task after the scheduler is running).
 */
void sensorTaskInit();

/**
 * @brief FreeRTOS task function — do not call directly.
 *
 * Continuously reads DHT22 and posts SensorData_t to xSensorQueue.
 */
void sensorTask(void* pvParameters);
