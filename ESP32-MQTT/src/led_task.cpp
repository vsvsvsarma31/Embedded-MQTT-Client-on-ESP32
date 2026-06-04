// ============================================================
// led_task.cpp — FreeRTOS LED Output Task
// ============================================================
#include "led_task.h"

// ---- Global queue handle ----------------------------------
QueueHandle_t xLedQueue = nullptr;

// ---- Public API -------------------------------------------

void ledTaskInit() {
    // Command queue holds fixed-size char buffers
    xLedQueue = xQueueCreate(10, LED_CMD_MAXLEN * sizeof(char));

    if (xLedQueue == nullptr) {
        Serial.println("[LEDTask] ✗ Failed to create command queue — halting.");
        while (true) vTaskDelay(portMAX_DELAY);
    }

    // Configure LED GPIO
    pinMode(LED_PIN, OUTPUT);
    digitalWrite(LED_PIN, LOW);
    Serial.printf("[LEDTask] LED configured on GPIO%d\n", LED_PIN);

    // Spawn the FreeRTOS task
    BaseType_t result = xTaskCreatePinnedToCore(
        ledTask,
        LED_TASK_NAME,
        LED_TASK_STACK,
        nullptr,
        LED_TASK_PRIORITY,
        nullptr,
        LED_TASK_CORE
    );

    if (result != pdPASS) {
        Serial.println("[LEDTask] ✗ Task creation failed — halting.");
        while (true) vTaskDelay(portMAX_DELAY);
    }

    Serial.printf("[LEDTask] Task created on core %d, priority %d\n",
                  LED_TASK_CORE, LED_TASK_PRIORITY);
}

void ledSendCommand(const char* command) {
    if (xLedQueue == nullptr) return;

    // Copy command into a fixed buffer to put on the queue
    char buf[LED_CMD_MAXLEN] = {0};
    strncpy(buf, command, LED_CMD_MAXLEN - 1);

    // Non-blocking send — drop if queue is full
    if (xQueueSend(xLedQueue, buf, 0) != pdTRUE) {
        Serial.println("[LEDTask] ⚠ Command queue full — command dropped.");
    }
}

// ---- Task Implementation ----------------------------------

void ledTask(void* pvParameters) {
    (void)pvParameters;

    char cmd[LED_CMD_MAXLEN];

    Serial.println("[LEDTask] Waiting for LED commands...");

    for (;;) {
        // Block indefinitely until a command arrives
        if (xQueueReceive(xLedQueue, cmd, portMAX_DELAY) == pdTRUE) {

            Serial.printf("[LEDTask] → Command received: \"%s\"\n", cmd);

            // ── Command dispatch ──────────────────────────────
            if (strncmp(cmd, "ON", LED_CMD_MAXLEN) == 0) {
                // ── ON ────────────────────────────────────────
                digitalWrite(LED_PIN, HIGH);
                Serial.println("[LEDTask] 💡 LED ON");

            } else if (strncmp(cmd, "OFF", LED_CMD_MAXLEN) == 0) {
                // ── OFF ───────────────────────────────────────
                digitalWrite(LED_PIN, LOW);
                Serial.println("[LEDTask] 🔴 LED OFF");

            } else if (strncmp(cmd, "BLINK", LED_CMD_MAXLEN) == 0) {
                // ── BLINK (3×) ────────────────────────────────
                Serial.printf("[LEDTask] ✨ Blinking %d times\n", LED_BLINK_COUNT);
                bool prevState = digitalRead(LED_PIN);  // restore afterwards

                for (uint8_t i = 0; i < LED_BLINK_COUNT; i++) {
                    digitalWrite(LED_PIN, HIGH);
                    vTaskDelay(pdMS_TO_TICKS(LED_BLINK_PERIOD_MS));
                    digitalWrite(LED_PIN, LOW);
                    vTaskDelay(pdMS_TO_TICKS(LED_BLINK_PERIOD_MS));
                }

                // Restore previous state after blink sequence
                digitalWrite(LED_PIN, prevState ? HIGH : LOW);

            } else {
                Serial.printf("[LEDTask] ⚠ Unknown command: \"%s\"\n", cmd);
            }
        }
    }
}
