// ============================================================
// mqtt_client.h — MQTT Manager wrapping PubSubClient
// ============================================================
// Provides a clean, high-level API over PubSubClient for
// connection management, publishing with retain/QoS flags,
// and subscribing with a unified message callback.
//
// Topic Convention (see README):
//   esp32/sensor/temperature  — published, QoS 1, retain
//   esp32/sensor/humidity     — published, QoS 1, retain
//   esp32/sensor/data         — published JSON bundle
//   esp32/control/led         — subscribed (ON/OFF/BLINK)
// ============================================================
#pragma once

#include <Arduino.h>
#include <PubSubClient.h>
#include <WiFi.h>
#include <functional>

// Topic definitions — single source of truth
#define MQTT_TOPIC_TEMPERATURE  "esp32/sensor/temperature"
#define MQTT_TOPIC_HUMIDITY     "esp32/sensor/humidity"
#define MQTT_TOPIC_DATA         "esp32/sensor/data"
#define MQTT_TOPIC_LED_CONTROL  "esp32/control/led"
#define MQTT_TOPIC_STATUS       "esp32/status"

// Default broker settings (overridable via begin())
#define MQTT_DEFAULT_PORT       1883
#define MQTT_KEEPALIVE_SEC      60
#define MQTT_RECONNECT_DELAY_MS 5000

// Callback type for incoming messages
using MQTTMessageCallback = std::function<void(const char* topic,
                                               const uint8_t* payload,
                                               unsigned int length)>;

class MQTTManager {
public:
    /**
     * @brief Initialise the MQTT manager.
     *
     * @param brokerIP  Broker hostname or IP string.
     * @param port      Broker port (default 1883).
     * @param clientID  Unique client identifier.
     */
    void begin(const char* brokerIP, uint16_t port, const char* clientID);

    /**
     * @brief Connect/reconnect to broker.
     *
     * Blocks for up to MQTT_RECONNECT_DELAY_MS between retries.
     * Publishes an online status message on connection.
     * @return true if connected.
     */
    bool connect();

    /**
     * @brief Publish a string payload to a topic.
     *
     * @param topic   Topic string.
     * @param payload Null-terminated payload.
     * @param retain  Set the MQTT retain flag (default false).
     * @return true on success.
     */
    bool publish(const char* topic, const char* payload, bool retain = false);

    /**
     * @brief Subscribe to a topic with a callback.
     *
     * Only a single application-level callback is used; topic
     * dispatch is handled internally via onMessage().
     *
     * @param topic Topic string (wildcards supported).
     */
    void subscribe(const char* topic);

    /**
     * @brief Register the application message callback.
     *
     * Called once from main.cpp after begin(). The callback
     * receives (topic, payload_bytes, length).
     */
    void onMessage(MQTTMessageCallback cb);

    /**
     * @brief MQTT keep-alive pump — call every loop() iteration.
     *
     * Also triggers auto-reconnect when the connection drops.
     */
    void loop();

    /** @return true if currently connected to the broker. */
    bool isConnected() const;

    /** @return Human-readable broker address. */
    String getBrokerAddress() const;

private:
    WiFiClient    _wifiClient;
    PubSubClient  _client;

    const char*  _brokerIP = nullptr;
    uint16_t     _port     = MQTT_DEFAULT_PORT;
    const char*  _clientID = nullptr;

    MQTTMessageCallback _userCallback = nullptr;

    uint32_t _lastReconnectAttempt = 0;

    // Internal PubSubClient callback — dispatches to _userCallback
    void _messageHandler(char* topic, uint8_t* payload, unsigned int length);
};

// Global singleton instance
extern MQTTManager mqttManager;
