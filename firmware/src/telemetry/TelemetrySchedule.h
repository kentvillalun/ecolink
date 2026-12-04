#pragma once

#include "PumpTelemetry.h"

class TelemetrySchedule {
public:
    enum class Report { None, Transition, Periodic };

    explicit TelemetrySchedule(uint32_t intervalMs) : intervalMs_(intervalMs) {}

    void begin(uint32_t now, PumpTelemetryState pump) {
        lastPeriodicMs_ = now;
        lastPump_ = pump;
    }

    Report next(uint32_t now, PumpTelemetryState pump) {
        const bool transitioned = lastPump_ != pump;
        lastPump_ = pump;
        if (now - lastPeriodicMs_ >= intervalMs_) {
            lastPeriodicMs_ = now;
            return Report::Periodic;
        }
        return transitioned ? Report::Transition : Report::None;
    }

private:
    const uint32_t intervalMs_;
    uint32_t lastPeriodicMs_ = 0;
    PumpTelemetryState lastPump_ = PumpTelemetryState::Idle;
};
