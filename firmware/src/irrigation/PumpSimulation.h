#pragma once

#include "PumpSimulationBuild.h"

#ifdef ECOLINK_PUMP_SIM
#include "PumpController.h"
#include "PumpOutput.h"

class PumpSimulation {
public:
    PumpSimulation();
    bool begin();
    void recordSoil(bool valid, uint32_t sampledAt);
    void recordFlow(bool valid, uint32_t sampledAt, uint32_t windowMs, uint64_t pulses);
    void tick();
    void pollSerial();

private:
    void handleCommand(uint32_t now);
    void syncOutput(uint32_t now);
    void printStatus() const;

    PumpController controller_;
    PumpOutput output_;
    PumpController::Inputs inputs_{};
    PumpController::Status lastReported_;
    char line_[32]{};
    uint8_t lineLength_ = 0;
    bool discardLine_ = false;
    bool ready_ = false;
};
#endif
