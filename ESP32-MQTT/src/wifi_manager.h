// ============================================================
// wifi_manager.h — WiFi Connection & Reconnect Manager
// ============================================================
// Provides a clean abstraction over the Arduino WiFi library
// for ESP32. Handles initial connection with retry logic and
// seamless background reconnection when the link drops.
// ============================================================
#pragma once

#include <Arduino.h>
#include <WiFi.h>

class WiFiManager {
public:
    /**
     * @brief Attempt to connect to the given SSID.
     *
     * Blocks until connected or MAX_RETRIES is exhausted.
     * Prints progress to Serial at 115200 baud.
     *
     * @param ssid     Network SSID string.
     * @param password Network password string.
     * @return true  if connected successfully.
     * @return false if all retry attempts failed.
     */
    bool connect(const char* ssid, const char* password);

    /**
     * @brief Non-blocking reconnect check.
     *
     * Call this from the main loop(). If the WiFi link is
     * down it will attempt to re-establish the connection.
     * Uses exponential backoff up to MAX_RETRIES attempts.
     */
    void reconnect();

    /**
     * @brief Query current WiFi status.
     * @return true if the station is connected and has an IP.
     */
    bool isConnected() const;

    /**
     * @brief Return the device's current IP address as a String.
     *        Returns "0.0.0.0" when not connected.
     */
    String getIPAddress() const;

private:
    static constexpr uint8_t  MAX_RETRIES    = 10;      ///< Max connection attempts
    static constexpr uint16_t RETRY_DELAY_MS = 500;     ///< Delay between retries (ms)

    const char* _ssid     = nullptr;
    const char* _password = nullptr;

    uint32_t _lastReconnectAttempt = 0;   ///< millis() timestamp of last reconnect try
    uint8_t  _reconnectCount       = 0;   ///< Number of reconnect attempts this session

    void _printStatus(const char* msg) const;
};

// Global singleton instance — include this header everywhere WiFi is needed.
extern WiFiManager wifiManager;
