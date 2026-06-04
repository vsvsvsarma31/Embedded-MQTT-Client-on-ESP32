// ============================================================
// led_task.h — FreeRTOS LED Output Task
// ============================================================
// Receives LED commands ("ON", "OFF", "BLINK") via a FreeRTOS
// queue. The queue is written by the MQTT callback when a
// message arrives on esp32/control/led.
// ============================================================
#pragma once

#include <Arduino.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>

// ---- Task configuration constants -------------------------
#define LED_TASK_NAME       "LEDTask"
#define LED_TASK_STACK      1536           ///< Stack in words
#define LED_TASK_PRIORITY   1              ///< Low priority — output task
#define LED_TASK_CORE       0              ///< Pin to core 0 (protocol core)

#define LED_PIN             2              ///< Built-in LED (GPIO2 on ESP32 DevKit)
#define LED_BLINK_COUNT     3              ///< Number of blinks for "BLINK" command
#define LED_BLINK_PERIOD_MS 200            ///< Blink half-period (ms)

#define LED_CMD_MAXLEN      8              ///< Max command string length

// ---- Command queue handle ---------------------------------
/** Queue of LED command strings (char arrays). */
extern QueueHandle_t xLedQueue;

// ---- Public API -------------------------------------------

/**
 * @brief Create the LEDTask and its command queue.
 *
 * Call once from setup().
 */
void ledTaskInit();

/**
 * @brief Send a command string to the LED task queue.
 *
 * Safe to call from any context (including MQTT callback).
 * Commands: "ON", "OFF", "BLINK"
 *
 * @param command Null-terminated command string.
 */
void ledSendCommand(const char* command);

/**
 * @brief FreeRTOS task function — do not call directly.
 */
void ledTask(void* pvParameters);
