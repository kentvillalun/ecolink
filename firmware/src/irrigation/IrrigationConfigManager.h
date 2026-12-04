#pragma once

#include "network/DeviceApiResponse.h"

class PumpController;

// Loop-owned configuration for the autonomous pump simulation.
class IrrigationConfigManager {
public:
    struct Settings {
        uint8_t startPercent;
        uint8_t stopPercent;
        uint32_t runtimeMs;
        uint32_t cooldownMs;
        uint16_t dryRaw;
        uint16_t wetRaw;
        double pulsesPerLitre;
    };

    enum class StageResult { Invalid, Unchanged, Staged };

    IrrigationConfigManager();
    StageResult stage(const DeviceApi::Configuration& response);
    bool applyPending(PumpController& controller);

    const Settings& defaults() const { return defaults_; }
    const Settings& active() const { return active_; }
    const Settings* pending() const { return hasPending_ ? &pending_ : nullptr; }

private:
    const Settings defaults_;
    Settings active_;
    Settings pending_{};
    bool hasPending_ = false;
};
