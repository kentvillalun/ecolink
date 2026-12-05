#pragma once

#include <stdint.h>

// Turns the once-per-second flow readings into one record per watering.
struct Watering {
    uint32_t startedAtMs;
    uint32_t endedAtMs;
    double litres;
};

class WateringDetector {
public:
    static constexpr double minimumFlowLpm = 0.3;   // below this counts as no water
    static constexpr uint32_t stopAfterMs = 5000;   // short gaps do not end a watering
    static constexpr double minimumLitres = 0.02;   // ignore tiny blips

    // Returns true once, when a watering has just finished.
    bool update(uint32_t now, bool flowValid, double flowLpm, uint32_t elapsedMs, Watering& finished) {
        if (flowValid && flowLpm >= minimumFlowLpm) {
            if (!active_) {
                active_ = true;
                current_ = {now - elapsedMs, now, 0.0};
            }
            current_.endedAtMs = now;
            current_.litres += flowLpm * elapsedMs / 60000.0;
            return false;
        }
        if (!active_ || now - current_.endedAtMs < stopAfterMs) {
            return false;
        }
        active_ = false;
        finished = current_;
        return finished.litres >= minimumLitres;
    }

private:
    bool active_ = false;
    Watering current_{};
};
