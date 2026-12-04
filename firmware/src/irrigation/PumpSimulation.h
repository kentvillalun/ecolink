#pragma once

#include "PumpSimulationBuild.h"

#ifdef ECOLINK_PUMP_SIM
#include "AutomaticIrrigation.h"
#include "PumpController.h"
#include "PumpOutput.h"
#include "telemetry/PumpTelemetry.h"

#ifdef ECOLINK_IRRIGATION_CONFIG_SIM
#include "IrrigationConfigManager.h"
class SoilMoistureSensor;
class WaterFlowSensor;
class SensorSnapshotStore;
#endif

class PumpSimulation {
public:
    PumpSimulation();
    bool begin();
    PumpTelemetryState telemetryState() const;
    void recordSoil(float percent, bool valid, uint32_t sampledAt);
    void recordFlow(bool valid, uint32_t sampledAt, uint32_t windowMs, uint64_t pulses);
    void tick();
    void pollSerial();
#ifdef ECOLINK_AUTO_IRRIGATION_SIM
    void evaluateAutomatic();
#endif
#ifdef ECOLINK_IRRIGATION_CONFIG_SIM
    void applyPendingConfiguration(uint32_t now, SoilMoistureSensor& soil, WaterFlowSensor& flow,
                                   SensorSnapshotStore& snapshots);
    bool usesConfiguredSoilCalibration() const;
    bool usesConfiguredFlowCalibration() const;
#endif

private:
    void handleCommand(uint32_t now);
    void syncOutput(uint32_t now);
    void printStatus() const;
#ifdef ECOLINK_AUTO_IRRIGATION_SIM
    void printAutomaticStatus(uint32_t now) const;
    AutomaticIrrigation automatic_;
#endif
#ifdef ECOLINK_IRRIGATION_CONFIG_SIM
    void printConfiguration() const;
    IrrigationConfigManager config_;
#endif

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
