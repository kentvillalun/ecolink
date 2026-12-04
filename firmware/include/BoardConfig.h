#pragma once

#include <stdint.h>

namespace BoardConfig {
constexpr uint8_t soilAdcBits = 12;
constexpr uint32_t soilSampleIntervalMs = 250;

constexpr uint8_t soilPin = 34;
// Provisional ADC guard bands near the rails, independent of calibration.
constexpr int soilElectricalMinRaw = 100;
constexpr int soilElectricalMaxRaw = 4000;

struct SoilCalibration {
    int dryRaw;
    int wetRaw;
    const char* label;
};

constexpr SoilCalibration soilSimulationCalibration{3000, 1200, "provisional-simulation"};
constexpr SoilCalibration soilPhysicalCalibration{3300, 1000, "measured-physical"};

#ifdef ECOLINK_PHYSICAL_BUILD
constexpr SoilCalibration soilCalibration = soilPhysicalCalibration;
#else
constexpr SoilCalibration soilCalibration = soilSimulationCalibration;
#endif

constexpr uint8_t dhtPin = 27;
constexpr uint32_t dhtSampleIntervalMs = 2500;

constexpr uint8_t flowPin = 26;
constexpr uint32_t flowSampleIntervalMs = 1000;
constexpr double flowProvisionalPulsesPerLitre = 450.0;

constexpr uint32_t snapshotReportIntervalMs = 10000;
constexpr uint32_t soilFreshnessMs = 5000;
constexpr uint32_t dhtFreshnessMs = 6000;
constexpr uint32_t flowFreshnessMs = 3000;

constexpr uint8_t pumpControlPin = 25;
// Wokwi-only settings. Physical pump and priming times are unverified.
constexpr uint8_t pumpSimulationPin = pumpControlPin;
constexpr uint32_t pumpSimulationRuntimeMs = 15000;
constexpr uint32_t pumpSimulationCooldownMs = 8000;
constexpr uint32_t pumpSimulationPrimingMs = 4000;
constexpr float autoIrrigationStartPercent = 30.0f;
constexpr float autoIrrigationStopPercent = 60.0f;
constexpr uint8_t autoIrrigationDryReadings = 3;
}
