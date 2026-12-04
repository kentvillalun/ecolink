#pragma once

#include <stdint.h>

class WaterFlowSensor {
public:
    struct Reading {
        uint64_t pulses;
        uint64_t totalPulses;
        uint32_t elapsedMs;
        uint32_t sampledAtMs;
        double flowRateLpm;
        double totalLitres;
        bool pulsesValid;
        bool flowValid;
        bool volumeValid;

        bool isFresh(uint32_t now, uint32_t maxAgeMs) const;
    };

    WaterFlowSensor(uint8_t pin, uint32_t sampleIntervalMs, double pulsesPerLitre);

    bool begin();
    void reconfigureCalibration(uint32_t now, double pulsesPerLitre);
    bool update(uint32_t now, Reading& reading);
    bool calibrationValid() const;

private:
    bool readCounter(int16_t& count) const;
    void pollCounter(uint32_t now);

    const uint8_t pin_;
    const uint32_t sampleIntervalMs_;
    double pulsesPerLitre_;
    uint32_t lastReportMs_ = 0;
    uint32_t lastPollMs_ = 0;
    int16_t lastCount_ = 0;
    uint64_t windowPulses_ = 0;
    uint64_t totalPulses_ = 0;
    bool counterReady_ = false;
    bool baselineValid_ = false;
    bool windowComplete_ = false;
    bool totalComplete_ = false;
};
