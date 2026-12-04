#include "AutomaticIrrigation.h"

#ifdef ECOLINK_AUTO_IRRIGATION_SIM
#include <cmath>

namespace {
constexpr uint32_t halfClockRange = uint32_t{1} << 31;
constexpr uint8_t requiredDryReadings = BoardConfig::autoIrrigationDryReadings;
}

void AutomaticIrrigation::arm() {
    resetQualification();
    inhibited_ = false;
}

void AutomaticIrrigation::inhibit() {
    resetQualification();
    inhibited_ = true;
}

void AutomaticIrrigation::resetQualification() {
    nextDryReading_ = 0;
    dryReadings_ = 0;
}

void AutomaticIrrigation::setThresholds(uint8_t startPercent, uint8_t stopPercent) {
    startPercent_ = startPercent;
    stopPercent_ = stopPercent;
    resetQualification();
}

void AutomaticIrrigation::invalidateSoil() {
    hasSample_ = false;
    valid_ = false;
    resetQualification();
}

bool AutomaticIrrigation::recordSoil(float percent, bool valid, uint32_t sampledAt, uint32_t now,
                                     bool eligible) {
    // Reject duplicates, older reports, and timestamps ahead of the current clock.
    const uint32_t sincePrevious = sampledAt - sampledAt_;
    if (now - sampledAt >= halfClockRange ||
        (hasSample_ && (sincePrevious == 0 || sincePrevious >= halfClockRange))) {
        return false;
    }

    if (!fresh(sampledAt)) {
        resetQualification();
    }
    hasSample_ = true;
    sampledAt_ = sampledAt;
    percent_ = percent;
    valid_ = valid && std::isfinite(percent) && percent >= 0.0f && percent <= 100.0f;

    if (inhibited_ || !eligible || !fresh(now) || percent_ >= startPercent_) {
        resetQualification();
    } else {
        drySampleTimes_[nextDryReading_] = sampledAt;
        nextDryReading_ = (nextDryReading_ + 1) % requiredDryReadings;
        if (dryReadings_ < requiredDryReadings) {
            ++dryReadings_;
        }
    }
    return true;
}

bool AutomaticIrrigation::takeStartRequest(uint32_t now) {
    if (!fresh(now)) {
        resetQualification();
    }
    if (qualifyingReadings(now) < requiredDryReadings) {
        return false;
    }
    resetQualification();
    return true;
}

bool AutomaticIrrigation::targetReached(uint32_t now) const {
    return fresh(now) && percent_ >= stopPercent_;
}

bool AutomaticIrrigation::soilValid() const {
    return valid_;
}

bool AutomaticIrrigation::inhibited() const {
    return inhibited_;
}

uint8_t AutomaticIrrigation::qualifyingReadings(uint32_t now) const {
    if (inhibited_ || !fresh(now)) {
        return 0;
    }
    // Walk backward from the newest sample so every counted reading is still fresh.
    uint8_t count = 0;
    while (count < dryReadings_) {
        const uint8_t slot = (nextDryReading_ + requiredDryReadings - 1 - count) % requiredDryReadings;
        if (now - drySampleTimes_[slot] >= BoardConfig::soilFreshnessMs) {
            break;
        }
        ++count;
    }
    return count;
}

bool AutomaticIrrigation::fresh(uint32_t now) const {
    return hasSample_ && valid_ && now - sampledAt_ < BoardConfig::soilFreshnessMs;
}
#endif
