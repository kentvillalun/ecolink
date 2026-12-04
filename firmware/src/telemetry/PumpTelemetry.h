#pragma once

#include <stdint.h>

#include "irrigation/PumpController.h"

// One value encodes the complete state/source pair.
enum class PumpTelemetryState : uint8_t { Idle, RunningAuto, RunningManual, Cooldown, Fault };

inline PumpTelemetryState pumpTelemetryState(PumpController::Status status) {
    using State = PumpController::State;
    using Source = PumpController::Source;
    switch (status.state) {
        case State::Idle: return PumpTelemetryState::Idle;
        case State::Running:
            if (status.source == Source::Auto) return PumpTelemetryState::RunningAuto;
            if (status.source == Source::Manual) return PumpTelemetryState::RunningManual;
            return PumpTelemetryState::Fault;
        case State::Cooldown: return PumpTelemetryState::Cooldown;
        case State::Fault: return PumpTelemetryState::Fault;
    }
    return PumpTelemetryState::Fault;
}
