#pragma once

#include <stdint.h>

class PumpController {
public:
    enum class State { Idle, Running, Cooldown, Fault };
    enum class Source { None, Auto, Manual };
    enum class Reason { None, ManualComplete, LocalStop, RuntimeLimit, SensorFault, NoFlow, OutputFault, TargetReached };
    enum class StartResult { Started, Disarmed, Busy, CoolingDown, FaultLatched, SensorUnavailable, Invalid };

    struct Limits {
        uint32_t runtimeMs;
        uint32_t cooldownMs;
        uint32_t primingMs;
        uint32_t soilFreshMs;
        uint32_t flowFreshMs;
    };

    struct Inputs {
        bool soilValid;
        uint32_t soilAt;
        bool flowValid;
        uint32_t flowAt;
        uint32_t flowWindowMs;
        uint64_t pulses;
    };

    struct Status {
        State state;
        Source source;
        Reason reason;
        bool armed;
    };

    explicit PumpController(Limits limits);
    bool setIdleTiming(uint32_t runtimeMs, uint32_t cooldownMs);
    bool arm();
    bool clearFault(uint32_t now, const Inputs& inputs);
    // Started here means the request could start. This check has no side effects.
    StartResult checkStart(Source source, uint32_t durationMs, uint32_t now, const Inputs& inputs) const;
    uint32_t manualRuntimeLimitMs() const;
    StartResult start(Source source, uint32_t durationMs, uint32_t now, const Inputs& inputs);
    void stop(uint32_t now);
    void stopAtTarget(uint32_t now, const Inputs& inputs);
    void failOutput(uint32_t now);
    void update(uint32_t now, const Inputs& inputs);
    Status status() const;

private:
    bool healthy(uint32_t now, const Inputs& inputs) const;
    void finish(State state, Reason reason, uint32_t now);
    void observeFlow(uint32_t now, uint32_t runAge, const Inputs& inputs);

    const Limits limits_;
    uint32_t runtimeMs_;
    uint32_t cooldownMs_;
    Status status_{State::Idle, Source::None, Reason::None, false};
    uint32_t stateSinceMs_ = 0;
    uint32_t manualDurationMs_ = 0;
    uint32_t lastWindowEndMs_ = 0; // Relative to run start. Zero means no full window seen.
    uint8_t zeroWindows_ = 0;
    bool primed_ = false;
};
