#include "PumpController.h"

namespace {
constexpr uint8_t noFlowWindowLimit = 2; // Provisional simulation setting.
}

PumpController::PumpController(Limits limits) : limits_(limits) {}

bool PumpController::healthy(uint32_t now, const Inputs& inputs) const {
    return inputs.soilValid && now - inputs.soilAt < limits_.soilFreshMs &&
           inputs.flowValid && inputs.flowWindowMs > 0 && now - inputs.flowAt < limits_.flowFreshMs;
}

bool PumpController::arm() {
    if (status_.state == State::Fault) {
        return false;
    }
    status_.armed = true;
    return true;
}

bool PumpController::clearFault(uint32_t now, const Inputs& inputs) {
    if (status_.state != State::Fault || !healthy(now, inputs)) {
        return false;
    }
    finish(State::Idle, Reason::None, now);
    return true;
}

PumpController::StartResult PumpController::start(Source source, uint32_t durationMs,
                                                   uint32_t now, const Inputs& inputs) {
    if (status_.state == State::Fault) {
        return StartResult::FaultLatched;
    }
    if (status_.state == State::Running) {
        return StartResult::Busy;
    }
    if (!status_.armed) {
        return StartResult::Disarmed;
    }
    if (!healthy(now, inputs)) {
        return StartResult::SensorUnavailable;
    }
    if (limits_.primingMs == 0 || limits_.runtimeMs < limits_.primingMs || source == Source::None ||
        (source == Source::Manual && durationMs == 0)) {
        return StartResult::Invalid;
    }
    if (status_.state == State::Cooldown && source != Source::Manual) {
        return StartResult::CoolingDown;
    }

    status_ = {State::Running, source, Reason::None, true};
    stateSinceMs_ = now;
    manualDurationMs_ = durationMs;
    lastWindowEndMs_ = 0;
    zeroWindows_ = 0;
    primed_ = false;
    return StartResult::Started;
}

void PumpController::finish(State state, Reason reason, uint32_t now) {
    status_ = {state, Source::None, reason, status_.armed && state != State::Fault};
    stateSinceMs_ = now;
}

void PumpController::stop(uint32_t now) {
    if (status_.state == State::Running) {
        finish(State::Cooldown, Reason::LocalStop, now);
    }
}

void PumpController::stopAtTarget(uint32_t now, const Inputs& inputs) {
    if (status_.state != State::Running || status_.source != Source::Auto) {
        return;
    }
    update(now, inputs);
    if (status_.state == State::Running) {
        if (primed_) {
            finish(State::Cooldown, Reason::TargetReached, now);
        } else {
            finish(State::Fault, Reason::NoFlow, now);
        }
    }
}

void PumpController::failOutput(uint32_t now) {
    finish(State::Fault, Reason::OutputFault, now);
}

void PumpController::observeFlow(uint32_t now, uint32_t runAge, const Inputs& inputs) {
    const uint32_t sampleAge = now - inputs.flowAt;
    if (sampleAge > runAge) {
        return;
    }
    const uint32_t windowEnd = runAge - sampleAge;
    if (windowEnd < inputs.flowWindowMs || windowEnd <= lastWindowEndMs_) {
        return; // Ignore partial startup windows, duplicates, and out-of-order samples.
    }

    const bool contiguous = windowEnd - inputs.flowWindowMs == lastWindowEndMs_;
    lastWindowEndMs_ = windowEnd;
    if (inputs.pulses > 0) {
        primed_ = primed_ || windowEnd <= limits_.primingMs;
        zeroWindows_ = 0;
    } else if (primed_) {
        zeroWindows_ = contiguous ? zeroWindows_ + 1 : 1;
    }
}

void PumpController::update(uint32_t now, const Inputs& inputs) {
    const uint32_t elapsed = now - stateSinceMs_;
    if (status_.state == State::Cooldown && elapsed >= limits_.cooldownMs) {
        finish(State::Idle, Reason::None, now);
        return;
    }
    if (status_.state != State::Running) {
        return;
    }
    if (!healthy(now, inputs)) {
        finish(State::Fault, Reason::SensorFault, now);
        return;
    }

    const bool manual = status_.source == Source::Manual;
    const bool manualDue = manual && elapsed >= manualDurationMs_;
    const bool manualAtLimit = manual && manualDurationMs_ == limits_.runtimeMs &&
                               elapsed == limits_.runtimeMs;
    if (elapsed >= limits_.runtimeMs && !manualAtLimit) {
        finish(State::Fault, Reason::RuntimeLimit, now);
        return;
    }

    observeFlow(now, elapsed, inputs);
    if ((!primed_ && (elapsed >= limits_.primingMs || manualDue)) ||
        zeroWindows_ >= noFlowWindowLimit) {
        finish(State::Fault, Reason::NoFlow, now);
    } else if (manualDue) {
        finish(State::Cooldown, Reason::ManualComplete, now);
    }
}

PumpController::Status PumpController::status() const {
    return status_;
}
