#pragma once

#include <stdint.h>

class SoilMoistureSensor {
public:
    struct Reading {
        int raw;
        float percent;
        bool valid;
    };

    SoilMoistureSensor(uint8_t pin, uint32_t sampleIntervalMs, int dryRaw, int wetRaw);

    void begin(uint32_t now);
    bool update(uint32_t now, Reading& reading);
    bool calibrationValid() const;

private:
    static constexpr int maxRaw = 4095;
    static constexpr uint8_t samplesPerReading = 8;

    const uint8_t pin_;
    const uint32_t sampleIntervalMs_;
    const int dryRaw_;
    const int wetRaw_;

    uint32_t lastSampleMs_ = 0;
    uint32_t sampleSum_ = 0;
    uint8_t sampleCount_ = 0;
};
