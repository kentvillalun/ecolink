#include "WifiManager.h"

#include <WiFi.h>

namespace {
constexpr uint32_t minimumRetryDelayMs = 1000;
}

WifiManager::WifiManager(const char* ssid, const char* password, int32_t channel,
                         uint32_t connectTimeoutMs, uint32_t retryDelayMs)
    : ssid_(ssid), password_(password), channel_(channel),
      connectTimeoutMs_(connectTimeoutMs == 0 ? 1 : connectTimeoutMs),
      retryDelayMs_(retryDelayMs < minimumRetryDelayMs ? minimumRetryDelayMs : retryDelayMs) {}

WifiManager::Event WifiManager::startAttempt(uint32_t now) {
    if (!WiFi.mode(WIFI_STA)) {
        return waitToRetry(now, Event::StationUnavailable);
    }
    WiFi.begin(ssid_, password_, channel_);
    state_ = State::Connecting;
    stateSinceMs_ = now;
    return Event::Connecting;
}

WifiManager::Event WifiManager::waitToRetry(uint32_t now, Event event) {
    state_ = State::Waiting;
    stateSinceMs_ = now;
    return event;
}

WifiManager::Event WifiManager::update(uint32_t now) {
    switch (state_) {
        case State::Idle:
            WiFi.persistent(false);
            WiFi.setAutoReconnect(false);
            return startAttempt(now);
        case State::Connecting:
            if (WiFi.status() == WL_CONNECTED) {
                state_ = State::Connected;
                return Event::Connected;
            }
            if (now - stateSinceMs_ >= connectTimeoutMs_) {
                WiFi.disconnect();
                return waitToRetry(now, Event::TimedOut);
            }
            break;
        case State::Connected:
            if (WiFi.status() != WL_CONNECTED) {
                WiFi.disconnect();
                return waitToRetry(now, Event::Disconnected);
            }
            break;
        case State::Waiting:
            if (now - stateSinceMs_ >= retryDelayMs_) {
                return startAttempt(now);
            }
            break;
    }
    return Event::None;
}

IPAddress WifiManager::localIp() const {
    return WiFi.localIP();
}

int32_t WifiManager::signalStrengthDbm() const {
    return WiFi.RSSI();
}
