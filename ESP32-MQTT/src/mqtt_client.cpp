// ============================================================
// mqtt_client.cpp — MQTT Manager wrapping PubSubClient
// ============================================================
#include "mqtt_client.h"

// Global singleton definition
MQTTManager mqttManager;

// ------------------------------------------------------------
// Public Methods
// ------------------------------------------------------------

void MQTTManager::begin(const char* brokerIP, uint16_t port, const char* clientID) {
    _brokerIP = brokerIP;
    _port     = port;
    _clientID = clientID;

    _client.setClient(_wifiClient);
    _client.setServer(_brokerIP, _port);
    _client.setKeepAlive(MQTT_KEEPALIVE_SEC);

    // Wire up the internal callback using a lambda that captures `this`
    _client.setCallback([this](char* topic, uint8_t* payload, unsigned int len) {
        this->_messageHandler(topic, payload, len);
    });

    Serial.println("[MQTTManager] Initialised.");
    Serial.printf("  Broker : %s:%d\n", _brokerIP, _port);
    Serial.printf("  Client : %s\n",    _clientID);
}

bool MQTTManager::connect() {
    if (_client.connected()) return true;

    uint8_t attempts = 0;
    while (!_client.connected() && attempts < 5) {
        Serial.printf("[MQTTManager] Connecting to broker (attempt %d/5)...\n",
                      ++attempts);

        // Last-will message — broker publishes if client disconnects ungracefully
        bool ok = _client.connect(
            _clientID,
            nullptr,           // username
            nullptr,           // password
            MQTT_TOPIC_STATUS, // LWT topic
            1,                 // LWT QoS
            true,              // LWT retain
            "offline"          // LWT payload
        );

        if (ok) {
            Serial.println("[MQTTManager] ✓ Connected to broker!");

            // Announce presence
            _client.publish(MQTT_TOPIC_STATUS, "online", /*retain=*/true);

            // Re-subscribe after every (re)connect
            subscribe(MQTT_TOPIC_LED_CONTROL);

            return true;
        }

        Serial.printf("[MQTTManager] Failed (rc=%d) — retry in %d ms\n",
                      _client.state(), MQTT_RECONNECT_DELAY_MS);
        vTaskDelay(pdMS_TO_TICKS(MQTT_RECONNECT_DELAY_MS));
    }

    Serial.println("[MQTTManager] ✗ Could not connect after 5 attempts.");
    return false;
}

bool MQTTManager::publish(const char* topic, const char* payload, bool retain) {
    if (!_client.connected()) {
        Serial.println("[MQTTManager] Publish skipped — not connected.");
        return false;
    }

    // PubSubClient::publish(topic, payload, retain)
    bool ok = _client.publish(topic, payload, retain);

    if (ok) {
        Serial.printf("[MQTTManager] ↑ PUB [%s] %s\n", topic, payload);
    } else {
        Serial.printf("[MQTTManager] ✗ Publish FAILED [%s]\n", topic);
    }
    return ok;
}

void MQTTManager::subscribe(const char* topic) {
    if (!_client.connected()) {
        Serial.println("[MQTTManager] Subscribe skipped — not connected.");
        return;
    }

    // QoS 1 subscription
    if (_client.subscribe(topic, 1)) {
        Serial.printf("[MQTTManager] ↓ SUB [%s] QoS=1\n", topic);
    } else {
        Serial.printf("[MQTTManager] ✗ Subscribe FAILED [%s]\n", topic);
    }
}

void MQTTManager::onMessage(MQTTMessageCallback cb) {
    _userCallback = cb;
}

void MQTTManager::loop() {
    if (!_client.connected()) {
        uint32_t now = millis();
        if (now - _lastReconnectAttempt >= MQTT_RECONNECT_DELAY_MS) {
            _lastReconnectAttempt = now;
            connect();
        }
        return;
    }
    _client.loop();   // Process incoming messages and keep-alive ping
}

bool MQTTManager::isConnected() const {
    return _client.connected();
}

String MQTTManager::getBrokerAddress() const {
    return String(_brokerIP) + ":" + String(_port);
}

// ------------------------------------------------------------
// Private Helpers
// ------------------------------------------------------------

void MQTTManager::_messageHandler(char* topic, uint8_t* payload, unsigned int length) {
    // Null-terminate the payload for safe string handling
    char buf[256] = {0};
    size_t copyLen = (length < sizeof(buf) - 1) ? length : sizeof(buf) - 1;
    memcpy(buf, payload, copyLen);

    Serial.printf("[MQTTManager] ↓ MSG [%s] → \"%s\"\n", topic, buf);

    // Dispatch to the registered application callback
    if (_userCallback) {
        _userCallback(topic, payload, length);
    }
}
