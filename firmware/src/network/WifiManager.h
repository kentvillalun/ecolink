#pragma once

#include <IPAddress.h>
#include <stdint.h>

class WifiManager {
public:
    enum class Event { None, Connecting, Connected, Disconnected, TimedOut, StationUnavailable };

    WifiManager(const char* ssid, const char* password, int32_t channel,
                uint32_t connectTimeoutMs, uint32_t retryDelayMs);

    Event update(uint32_t now);
    IPAddress localIp() const;
    int32_t signalStrengthDbm() const;

private:
    enum class State { Idle, Connecting, Connected, Waiting };

    Event startAttempt(uint32_t now);
    Event waitToRetry(uint32_t now, Event event);

    const char* const ssid_;
    const char* const password_;
    const int32_t channel_;
    const uint32_t connectTimeoutMs_;
    const uint32_t retryDelayMs_;
    State state_ = State::Idle;
    uint32_t stateSinceMs_ = 0;
};
