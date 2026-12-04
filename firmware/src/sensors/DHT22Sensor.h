#pragma once

#include <DHT.h>
#include <stdint.h>

class DHT22Sensor {
public:
    struct Reading {
        float temperatureC;
        float humidityPercent;
        bool temperatureValid;
        bool humidityValid;
        uint32_t sampledAtMs;

        bool isFresh(uint32_t now, uint32_t maxAgeMs) const;
    };

    DHT22Sensor(uint8_t pin, uint32_t sampleIntervalMs);

    void begin(uint32_t now);
    bool update(uint32_t now, Reading& reading);

private:
    DHT sensor_;
    const uint32_t sampleIntervalMs_;
    uint32_t lastAttemptMs_ = 0;
};
