#pragma once

#include "PumpSimulationBuild.h"

#ifdef ECOLINK_AUTO_IRRIGATION_SIM
#include <stdint.h>

#include "BoardConfig.h"

class AutomaticIrrigation {
public:
    void arm();
    void inhibit();
    void resetQualification();
    void setThresholds(uint8_t startPercent, uint8_t stopPercent);
    void invalidateSoil();
    bool recordSoil(float percent, bool valid, uint32_t sampledAt, uint32_t now, bool eligible);
    bool takeStartRequest(uint32_t now);
    bool targetReached(uint32_t now) const;
    bool soilValid() const;
    bool inhibited() const;
    uint8_t qualifyingReadings(uint32_t now) const;

private:
    bool fresh(uint32_t now) const;

    float percent_ = 0.0f;
    float startPercent_ = BoardConfig::autoIrrigationStartPercent;
    float stopPercent_ = BoardConfig::autoIrrigationStopPercent;
    uint32_t sampledAt_ = 0;
    uint32_t drySampleTimes_[BoardConfig::autoIrrigationDryReadings]{};
    uint8_t nextDryReading_ = 0;
    uint8_t dryReadings_ = 0;
    bool hasSample_ = false;
    bool valid_ = false;
    bool inhibited_ = true;
};
#endif
