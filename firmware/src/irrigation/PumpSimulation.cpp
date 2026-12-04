#include "PumpSimulation.h"

#ifdef ECOLINK_PUMP_SIM
#include <Arduino.h>
#include <cstring>

#include "BoardConfig.h"

#ifdef ECOLINK_IRRIGATION_CONFIG_SIM
#include "network/DeviceConfigurationMailbox.h"
#include "telemetry/SensorSnapshot.h"
#endif

namespace {
using State = PumpController::State;
using Source = PumpController::Source;
using Reason = PumpController::Reason;
using StartResult = PumpController::StartResult;
constexpr uint8_t serialBytesPerPoll = 24;

const char* stateLabel(State state) {
    switch (state) {
        case State::Idle: return "IDLE";
        case State::Running: return "RUNNING";
        case State::Cooldown: return "COOLDOWN";
        case State::Fault: return "FAULT";
    }
    return "unknown";
}

const char* sourceLabel(Source source) {
    switch (source) {
        case Source::None: return "null";
        case Source::Auto: return "AUTO";
        case Source::Manual: return "MANUAL";
    }
    return "unknown";
}

const char* reasonLabel(Reason reason) {
    switch (reason) {
        case Reason::None: return "none";
        case Reason::ManualComplete: return "MANUAL_COMPLETE";
        case Reason::LocalStop: return "LOCAL_STOP";
        case Reason::RuntimeLimit: return "RUNTIME_LIMIT";
        case Reason::SensorFault: return "SENSOR_FAULT";
        case Reason::NoFlow: return "NO_FLOW";
        case Reason::OutputFault: return "OUTPUT_FAULT";
        case Reason::TargetReached: return "TARGET_REACHED";
    }
    return "unknown";
}

const char* startLabel(StartResult result) {
    switch (result) {
        case StartResult::Started: return "accepted";
        case StartResult::Disarmed: return "rejected: disarmed";
        case StartResult::Busy: return "rejected: already running";
        case StartResult::CoolingDown: return "rejected: cooldown";
        case StartResult::FaultLatched: return "rejected: fault latched";
        case StartResult::SensorUnavailable: return "rejected: control input unavailable";
        case StartResult::Invalid: return "rejected: invalid request";
    }
    return "rejected";
}

uint32_t parseDurationMs(const char* text) {
    uint32_t seconds = 0;
    for (; *text; ++text) {
        if (*text < '0' || *text > '9') {
            return 0;
        }
        const uint32_t digit = *text - '0';
        if (seconds > (UINT32_MAX / 1000 - digit) / 10) {
            return 0;
        }
        seconds = seconds * 10 + digit;
    }
    return seconds * 1000;
}

#ifdef ECOLINK_IRRIGATION_CONFIG_SIM
constexpr char demoConfig[] = R"({"status":"success","config":{"startThresholdPercent":40,)"
                              R"("stopThresholdPercent":65,"runtimeLimitSeconds":12,"cooldownSeconds":10,)"
                              R"("pulsesPerLitre":500,"soilDryRaw":3200,"soilWetRaw":1300},)"
                              R"("command":{"id":"6f1c1c1e-0a0e-4c1b-9d1d-0f6f7a2b3c4d",)"
                              R"("durationSeconds":5,"expiresAt":"2099-01-01T00:00:00.000Z"}})";
constexpr char defaultConfig[] = R"({"status":"success","config":{"startThresholdPercent":30,)"
                                 R"("stopThresholdPercent":60,"runtimeLimitSeconds":15,"cooldownSeconds":8,)"
                                 R"("pulsesPerLitre":null,"soilDryRaw":null,"soilWetRaw":null},"command":null})";

void offerFixture(const char* body, size_t length) {
    DeviceApi::DeviceApiResponse response;
    if (DeviceApi::parseResponse(body, length, {false, 0}, response) != DeviceApi::ParseStatus::Valid) {
        Serial.println("Pump sim configuration fixture could not be parsed.");
    } else if (!DeviceApi::configurationMailbox().offer(response.config)) {
        Serial.println("Pump sim configuration mailbox busy. Retry command.");
    }
}
#endif
}

PumpSimulation::PumpSimulation()
    : controller_({BoardConfig::pumpSimulationRuntimeMs, BoardConfig::pumpSimulationCooldownMs,
                   BoardConfig::pumpSimulationPrimingMs, BoardConfig::soilFreshnessMs,
                   BoardConfig::flowFreshnessMs}),
      output_(BoardConfig::pumpSimulationPin, PumpOutput::Polarity::ActiveHigh),
      lastReported_(controller_.status()) {}

bool PumpSimulation::begin() {
    ready_ = output_.begin();
    return ready_;
}

PumpTelemetryState PumpSimulation::telemetryState() const {
    return pumpTelemetryState(controller_.status());
}

void PumpSimulation::recordSoil(float percent, bool valid, uint32_t sampledAt) {
#ifdef ECOLINK_AUTO_IRRIGATION_SIM
    const auto status = controller_.status();
    if (!automatic_.recordSoil(percent, valid, sampledAt, millis(), status.armed && status.state == State::Idle)) {
        return;
    }
    valid = automatic_.soilValid();
#else
    (void)percent;
#endif
    inputs_.soilValid = valid;
    inputs_.soilAt = sampledAt;
    tick();
}

void PumpSimulation::recordFlow(bool valid, uint32_t sampledAt, uint32_t windowMs, uint64_t pulses) {
    inputs_.flowValid = valid;
    inputs_.flowAt = sampledAt;
    inputs_.flowWindowMs = windowMs;
    inputs_.pulses = pulses;
    tick();
}

void PumpSimulation::printStatus() const {
    const auto status = controller_.status();
    Serial.printf("Pump sim %s source=%s armed=%s reason=%s\r\n", stateLabel(status.state),
                  sourceLabel(status.source), status.armed ? "yes" : "no", reasonLabel(status.reason));
}

void PumpSimulation::syncOutput(uint32_t now) {
    if (!output_.apply(controller_.status().state == State::Running)) {
        controller_.failOutput(now);
        output_.apply(false);
    }
    const auto status = controller_.status();
#ifdef ECOLINK_AUTO_IRRIGATION_SIM
    if (status.state == State::Fault) {
        automatic_.inhibit();
    } else if (status.state != State::Idle || !status.armed) {
        automatic_.resetQualification();
    }
#endif
    if (status.state != lastReported_.state || status.source != lastReported_.source ||
        status.reason != lastReported_.reason || status.armed != lastReported_.armed) {
        lastReported_ = status;
        printStatus();
    }
}

void PumpSimulation::tick() {
    if (ready_) {
        const uint32_t now = millis();
        controller_.update(now, inputs_);
        syncOutput(now);
    }
}

#ifdef ECOLINK_AUTO_IRRIGATION_SIM
void PumpSimulation::evaluateAutomatic() {
    if (!ready_) {
        return;
    }
    const uint32_t now = millis();
    const auto status = controller_.status();
    if (status.state == State::Running && status.source == Source::Auto && automatic_.targetReached(now)) {
        controller_.stopAtTarget(now, inputs_);
        syncOutput(now);
    } else if (status.state == State::Idle && status.armed && automatic_.takeStartRequest(now)) {
        const auto result = controller_.start(Source::Auto, 0, now, inputs_);
        if (result != StartResult::Started) {
            Serial.printf("Pump sim automatic start %s.\r\n", startLabel(result));
        }
        syncOutput(now);
    }
}

void PumpSimulation::printAutomaticStatus(uint32_t now) const {
    Serial.printf("Pump sim automatic %s, qualifying dry readings=%u/%u.\r\n",
                  automatic_.inhibited() ? "inhibited" : "enabled",
                  static_cast<unsigned>(automatic_.qualifyingReadings(now)),
                  static_cast<unsigned>(BoardConfig::autoIrrigationDryReadings));
}
#endif

#ifdef ECOLINK_IRRIGATION_CONFIG_SIM
bool PumpSimulation::usesConfiguredSoilCalibration() const {
    return config_.active().dryRaw != config_.defaults().dryRaw || config_.active().wetRaw != config_.defaults().wetRaw;
}

bool PumpSimulation::usesConfiguredFlowCalibration() const {
    return config_.active().pulsesPerLitre != config_.defaults().pulsesPerLitre;
}

void PumpSimulation::printConfiguration() const {
    const auto& active = config_.active();
    Serial.printf("Pump sim config start=%u stop=%u runtimeMs=%lu cooldownMs=%lu dry=%u wet=%u "
                  "pulsesPerLitre=%.3f pending=%s\r\n",
                  static_cast<unsigned>(active.startPercent), static_cast<unsigned>(active.stopPercent),
                  static_cast<unsigned long>(active.runtimeMs), static_cast<unsigned long>(active.cooldownMs),
                  static_cast<unsigned>(active.dryRaw), static_cast<unsigned>(active.wetRaw),
                  active.pulsesPerLitre, config_.pending() ? "yes" : "no");
}

void PumpSimulation::applyPendingConfiguration(uint32_t now, SoilMoistureSensor& soil,
                                               WaterFlowSensor& flow, SensorSnapshotStore& snapshots) {
    if (!ready_) return;
    DeviceApi::Configuration response;
    if (DeviceApi::configurationMailbox().take(response)) {
        const auto result = config_.stage(response);
        if (result == IrrigationConfigManager::StageResult::Invalid) {
            Serial.println("Pump sim configuration rejected by local limits.");
        } else if (result == IrrigationConfigManager::StageResult::Staged) {
            Serial.println("Pump sim configuration staged until idle.");
        }
    }

    const auto previous = config_.active();
    if (!config_.applyPending(controller_)) return;
    const auto& active = config_.active();

    // This whole transition runs on the loop before automatic evaluation or a snapshot.
    automatic_.setThresholds(active.startPercent, active.stopPercent);
    if (active.dryRaw != previous.dryRaw || active.wetRaw != previous.wetRaw) {
        soil.reconfigureCalibration(now, active.dryRaw, active.wetRaw);
        snapshots.invalidateSoil();
        automatic_.invalidateSoil();
        inputs_.soilValid = false;
    }
    if (active.pulsesPerLitre != previous.pulsesPerLitre) {
        flow.reconfigureCalibration(now, active.pulsesPerLitre);
        snapshots.invalidateFlow();
        inputs_.flowValid = false;
    }
    Serial.println("Pump sim configuration applied.");
    printConfiguration();
}
#endif

void PumpSimulation::handleCommand(uint32_t now) {
    if (std::strcmp(line_, "arm") == 0) {
        if (!controller_.arm()) {
            Serial.println("Pump sim arm rejected: fault latched.");
        }
#ifdef ECOLINK_AUTO_IRRIGATION_SIM
        else {
            automatic_.arm();
        }
#endif
    } else if (std::strcmp(line_, "clear") == 0) {
        if (!controller_.clearFault(now, inputs_)) {
            Serial.println("Pump sim clear rejected: requires a fault and healthy inputs.");
        }
    } else if (std::strcmp(line_, "stop") == 0) {
        controller_.stop(now);
#ifdef ECOLINK_AUTO_IRRIGATION_SIM
        automatic_.inhibit();
        printAutomaticStatus(now);
#endif
#ifdef ECOLINK_IRRIGATION_CONFIG_SIM
    } else if (std::strcmp(line_, "config demo") == 0) {
        offerFixture(demoConfig, sizeof(demoConfig) - 1);
    } else if (std::strcmp(line_, "config defaults") == 0) {
        offerFixture(defaultConfig, sizeof(defaultConfig) - 1);
    } else if (std::strcmp(line_, "config status") == 0) {
        printConfiguration();
#endif
    } else if (std::strcmp(line_, "status") == 0) {
        printStatus();
#ifdef ECOLINK_AUTO_IRRIGATION_SIM
        printAutomaticStatus(now);
    } else if (std::strcmp(line_, "auto") == 0) {
        printAutomaticStatus(now);
#endif
    } else if (std::strncmp(line_, "manual ", 7) == 0
#ifndef ECOLINK_AUTO_IRRIGATION_SIM
               || std::strcmp(line_, "auto") == 0
#endif
    ) {
        const bool manual = line_[0] == 'm';
        const auto result = controller_.start(manual ? Source::Manual : Source::Auto,
                                              manual ? parseDurationMs(line_ + 7) : 0, now, inputs_);
        syncOutput(now);
        const bool outputFailed = result == StartResult::Started && controller_.status().state == State::Fault;
        Serial.printf("Pump sim start %s.\r\n", outputFailed ? "rejected: output fault" : startLabel(result));
        return;
    } else {
        Serial.println("Pump sim invalid command. Use status, arm, auto, manual <seconds>, stop, or clear.");
    }
    syncOutput(now);
}

void PumpSimulation::pollSerial() {
    if (!ready_) {
        return;
    }
    for (uint8_t i = 0; i < serialBytesPerPoll && Serial.available() > 0; ++i) {
        const int ch = Serial.read();
        if (ch < 0) {
            return;
        }
        if (ch == '\r' || ch == '\n') {
            if (discardLine_) {
                Serial.println("Pump sim malformed or oversized command rejected.");
            } else if (lineLength_ > 0) {
                line_[lineLength_] = '\0';
                tick();
                handleCommand(millis());
            }
            discardLine_ = false;
            lineLength_ = 0;
        } else if (!discardLine_) {
            if (ch < ' ' || ch > '~' || lineLength_ == sizeof(line_) - 1) {
                discardLine_ = true;
            } else {
                line_[lineLength_++] = static_cast<char>(ch);
            }
        }
    }
}
#endif
