#pragma once

#include <stdint.h>

class SoilMoistureSensor {
public:
    struct Reading {
        int raw;
        float percent;
        bool valid;
    };

    struct ElectricalRange {
        int minRaw;
        int maxRaw;
    };

    SoilMoistureSensor(uint8_t pin, uint32_t sampleIntervalMs, int dryRaw, int wetRaw,
                       ElectricalRange electricalRange);

    void begin(uint32_t now);
    void reconfigureCalibration(uint32_t now, int dryRaw, int wetRaw);
    bool update(uint32_t now, Reading& reading);
    bool calibrationValid() const;

private:
    static constexpr int maxRaw = 4095;
    static constexpr uint8_t samplesPerReading = 8;

    const uint8_t pin_;
    const uint32_t sampleIntervalMs_;
    int dryRaw_;
    int wetRaw_;
    const ElectricalRange electricalRange_;

    uint32_t lastSampleMs_ = 0;
    uint32_t sampleSum_ = 0;
    uint8_t sampleCount_ = 0;
};
