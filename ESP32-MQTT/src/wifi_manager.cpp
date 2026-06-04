// ============================================================
// wifi_manager.cpp — WiFi Connection & Reconnect Manager
// ============================================================
#include "wifi_manager.h"

// Global singleton definition
WiFiManager wifiManager;

// ------------------------------------------------------------
// Public Methods
// ------------------------------------------------------------

bool WiFiManager::connect(const char* ssid, const char* password) {
    _ssid     = ssid;
    _password = password;

    Serial.println();
    Serial.println("==========================================");
    Serial.println(" WiFiManager: Starting connection attempt");
    Serial.println("==========================================");
    Serial.printf(" SSID: %s\n", _ssid);

    WiFi.mode(WIFI_STA);
    WiFi.begin(_ssid, _password);

    uint8_t attempts = 0;
    while (WiFi.status() != WL_CONNECTED && attempts < MAX_RETRIES) {
        vTaskDelay(pdMS_TO_TICKS(RETRY_DELAY_MS));
        attempts++;
        Serial.printf(" [%2d/%2d] Connecting", attempts, MAX_RETRIES);
        // Print a dot progress indicator
        for (uint8_t i = 0; i < attempts; i++) Serial.print('.');
        Serial.println();
    }

    if (WiFi.status() == WL_CONNECTED) {
        Serial.println();
        Serial.println(" ✓ WiFi connected successfully!");
        Serial.printf("   IP Address : %s\n", WiFi.localIP().toString().c_str());
        Serial.printf("   Signal     : %d dBm\n", WiFi.RSSI());
        Serial.printf("   Channel    : %d\n",     WiFi.channel());
        Serial.println("==========================================");
        _reconnectCount = 0;
        return true;
    }

    Serial.println();
    Serial.println(" ✗ WiFi connection FAILED after all retries.");
    Serial.println("==========================================");
    return false;
}

void WiFiManager::reconnect() {
    if (WiFi.status() == WL_CONNECTED) {
        _reconnectCount = 0;   // reset backoff when healthy
        return;
    }

    // Only attempt reconnect every RETRY_DELAY_MS × backoff milliseconds
    uint32_t backoff = RETRY_DELAY_MS * (1u << min(_reconnectCount, (uint8_t)5));
    if ((millis() - _lastReconnectAttempt) < backoff) {
        return;  // not time yet
    }

    _lastReconnectAttempt = millis();
    _reconnectCount++;

    Serial.printf("[WiFiManager] Reconnect attempt #%d (backoff %lu ms) ...\n",
                  _reconnectCount, (unsigned long)backoff);

    WiFi.disconnect();
    WiFi.begin(_ssid, _password);

    // Short busy-wait (up to 3 s) so a fast reconnect doesn't flood the log
    uint32_t start = millis();
    while (WiFi.status() != WL_CONNECTED && (millis() - start) < 3000) {
        vTaskDelay(pdMS_TO_TICKS(100));
    }

    if (WiFi.status() == WL_CONNECTED) {
        Serial.printf("[WiFiManager] Reconnected! IP: %s\n",
                      WiFi.localIP().toString().c_str());
        _reconnectCount = 0;
    } else {
        Serial.println("[WiFiManager] Reconnect attempt failed — will retry.");
    }
}

bool WiFiManager::isConnected() const {
    return WiFi.status() == WL_CONNECTED;
}

String WiFiManager::getIPAddress() const {
    if (!isConnected()) return String("0.0.0.0");
    return WiFi.localIP().toString();
}

// ------------------------------------------------------------
// Private Helpers
// ------------------------------------------------------------

void WiFiManager::_printStatus(const char* msg) const {
    Serial.printf("[WiFiManager] %s\n", msg);
}
