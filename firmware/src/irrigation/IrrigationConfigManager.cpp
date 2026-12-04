#include "IrrigationConfigManager.h"

#include "BoardConfig.h"
#include "PumpController.h"
#include <cmath>

namespace {
using Settings = IrrigationConfigManager::Settings;
constexpr uint16_t minimumSoilSpan = 400; // At most 0.25 percentage points per ADC count.
// Simulation bounds around 450 pulses/L. At 650 and 30 L/min, 100 seconds
// yields 32500 pulses, within the PCNT single-wrap polling assumption.
constexpr double minimumPulsesPerLitre = 225.0;
constexpr double maximumPulsesPerLitre = 650.0;

bool sameSettings(const Settings& a, const Settings& b) {
    return a.startPercent == b.startPercent && a.stopPercent == b.stopPercent &&
           a.runtimeMs == b.runtimeMs && a.cooldownMs == b.cooldownMs &&
           a.dryRaw == b.dryRaw && a.wetRaw == b.wetRaw && a.pulsesPerLitre == b.pulsesPerLitre;
}
}

IrrigationConfigManager::IrrigationConfigManager()
    : defaults_{static_cast<uint8_t>(BoardConfig::autoIrrigationStartPercent),
                static_cast<uint8_t>(BoardConfig::autoIrrigationStopPercent),
                BoardConfig::pumpSimulationRuntimeMs, BoardConfig::pumpSimulationCooldownMs,
                BoardConfig::soilSimulationCalibration.dryRaw, BoardConfig::soilSimulationCalibration.wetRaw,
                BoardConfig::flowProvisionalPulsesPerLitre},
      active_(defaults_) {}

IrrigationConfigManager::StageResult IrrigationConfigManager::stage(const DeviceApi::Configuration& response) {
    if (response.startThresholdPercent >= response.stopThresholdPercent ||
        response.stopThresholdPercent > 100 ||
        response.runtimeLimitSeconds <= BoardConfig::pumpSimulationPrimingMs / 1000 ||
        response.runtimeLimitSeconds > DeviceApi::maxDurationSeconds ||
        response.cooldownSeconds > DeviceApi::maxDurationSeconds) {
        return StageResult::Invalid;
    }

    Settings candidate = defaults_;
    candidate.startPercent = response.startThresholdPercent; // Zero disables automatic qualification.
    candidate.stopPercent = response.stopThresholdPercent;
    const uint32_t runtimeMs = response.runtimeLimitSeconds * 1000;
    const uint32_t cooldownMs = response.cooldownSeconds * 1000;
    if (runtimeMs < defaults_.runtimeMs) candidate.runtimeMs = runtimeMs;
    if (cooldownMs > defaults_.cooldownMs) candidate.cooldownMs = cooldownMs;

    const auto& dry = response.soilDryRaw;
    const auto& wet = response.soilWetRaw;
    if (dry.hasValue != wet.hasValue) return StageResult::Invalid;
    if (dry.hasValue) {
        if (wet.value < BoardConfig::soilElectricalMinRaw || dry.value > BoardConfig::soilElectricalMaxRaw ||
            static_cast<int>(dry.value) - static_cast<int>(wet.value) < minimumSoilSpan) {
            return StageResult::Invalid;
        }
        candidate.dryRaw = dry.value;
        candidate.wetRaw = wet.value;
    }

    if (response.pulsesPerLitre.hasValue) {
        const double value = response.pulsesPerLitre.value;
        if (!std::isfinite(value) || value < minimumPulsesPerLitre || value > maximumPulsesPerLitre) {
            return StageResult::Invalid;
        }
        candidate.pulsesPerLitre = value;
    }

    if (sameSettings(candidate, active_)) {
        // The latest valid response supersedes any older pending change.
        hasPending_ = false;
        return StageResult::Unchanged;
    }
    if (hasPending_ && sameSettings(candidate, pending_)) return StageResult::Unchanged;
    pending_ = candidate;
    hasPending_ = true;
    return StageResult::Staged;
}

bool IrrigationConfigManager::applyPending(PumpController& controller) {
    if (!hasPending_ || !controller.setIdleTiming(pending_.runtimeMs, pending_.cooldownMs)) return false;
    active_ = pending_;
    hasPending_ = false;
    return true;
}
