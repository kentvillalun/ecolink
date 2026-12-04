#include <Arduino.h>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>

#include "BoardConfig.h"
#include "telemetry/SensorSnapshot.h"
#include "telemetry/TelemetryPreview.h"
#include "telemetry/TelemetrySchedule.h"

namespace {
using State = PumpController::State;
using Source = PumpController::Source;
using Reason = PumpController::Reason;
using Report = TelemetrySchedule::Report;
constexpr PumpController::Limits safety{15000, 8000, 4000, 5000, 3000};
constexpr SensorFreshnessLimits freshness{5000, 6000, 3000};

#define CHECK(condition) do { \
    if (!(condition)) { \
        std::fprintf(stderr, "line %d: %s\n", __LINE__, #condition); \
        std::exit(1); \
    } \
} while (false)

PumpController::Inputs healthy(uint32_t now, uint64_t pulses = 75) {
    return {true, now, true, now, 1000, pulses};
}

std::string serialize(const SensorSnapshot& snapshot) {
    Print output;
    writeTelemetryJson(output, snapshot);
    return output.output;
}

void expectState(const PumpController& pump, uint32_t now, const char* state, const char* source) {
    const auto snapshot = SensorSnapshotStore{}.capture(now, freshness, pumpTelemetryState(pump.status()));
    CHECK(serialize(snapshot) ==
          std::string(R"({"soilRaw":null,"soilMoisturePercent":null,"temperatureC":null,"humidityPercent":null,)"
                      R"("flowRateLpm":null,"pumpState":")") + state + R"(","pumpSource":)" + source + "}");
}

void stateAndTransitions() {
    const uint32_t boot = UINT32_MAX - 3000;
    PumpController pump(safety);
    TelemetrySchedule schedule(BoardConfig::snapshotReportIntervalMs);
    schedule.begin(boot, pumpTelemetryState(pump.status()));
    expectState(pump, boot, "IDLE", "null");
    CHECK(schedule.next(boot + 1, pumpTelemetryState(pump.status())) == Report::None);
    CHECK(pump.arm());
    CHECK(schedule.next(boot + 2, pumpTelemetryState(pump.status())) == Report::None);
    CHECK(pump.start(Source::Auto, 0, boot + 10, healthy(boot + 10)) == PumpController::StartResult::Started);
    expectState(pump, boot + 10, "RUNNING", "\"AUTO\"");
    CHECK(schedule.next(boot + 10, pumpTelemetryState(pump.status())) == Report::Transition);
    CHECK(schedule.next(boot + 10, pumpTelemetryState(pump.status())) == Report::None);
    pump.update(boot + 1010, healthy(boot + 1010));
    pump.stopAtTarget(boot + 1510, healthy(boot + 1510));
    expectState(pump, boot + 1510, "COOLDOWN", "null");
    CHECK(pump.status().reason == Reason::TargetReached);
    CHECK(schedule.next(boot + 1510, pumpTelemetryState(pump.status())) == Report::Transition);
    pump.update(boot + 9510, healthy(boot + 9510));
    expectState(pump, boot + 9510, "IDLE", "null");
    CHECK(schedule.next(boot + 9510, pumpTelemetryState(pump.status())) == Report::Transition);

    const uint32_t manualStart = boot + 10000;
    CHECK(pump.start(Source::Manual, 5000, manualStart, healthy(manualStart)) ==
          PumpController::StartResult::Started);
    expectState(pump, manualStart, "RUNNING", "\"MANUAL\"");
    // A simultaneous periodic deadline and transition need only one snapshot.
    CHECK(schedule.next(manualStart, pumpTelemetryState(pump.status())) == Report::Periodic);
    CHECK(schedule.next(manualStart + 1, pumpTelemetryState(pump.status())) == Report::None);
    for (uint32_t ms = 1000; ms <= 5000; ms += 1000) pump.update(manualStart + ms, healthy(manualStart + ms));
    CHECK(pump.status().reason == Reason::ManualComplete);
    expectState(pump, manualStart + 5000, "COOLDOWN", "null");
    CHECK(schedule.next(manualStart + 5000, pumpTelemetryState(pump.status())) == Report::Transition);
    CHECK(pump.start(Source::Manual, 5000, manualStart + 5001, healthy(manualStart + 5001)) ==
          PumpController::StartResult::Started);
    pump.stop(manualStart + 5002);
    CHECK(pump.status().reason == Reason::LocalStop);
    expectState(pump, manualStart + 5002, "COOLDOWN", "null");
    CHECK(schedule.next(manualStart + 5002, pumpTelemetryState(pump.status())) == Report::None);
    CHECK(schedule.next(boot + 20000, pumpTelemetryState(pump.status())) == Report::Periodic);
    CHECK(schedule.next(boot + 20001, pumpTelemetryState(pump.status())) == Report::None);
}

void faultsAndFreshness() {
    const uint32_t start = 50;
    for (const Reason reason : {Reason::RuntimeLimit, Reason::NoFlow, Reason::SensorFault, Reason::OutputFault}) {
        PumpController pump(safety);
        CHECK(pump.arm() && pump.start(Source::Auto, 0, start, healthy(start)) ==
              PumpController::StartResult::Started);
        uint32_t now = start + 4000;
        if (reason == Reason::RuntimeLimit) {
            for (uint32_t ms = 1000; ms <= 15000; ms += 1000) pump.update(start + ms, healthy(start + ms));
            now = start + 15000;
        } else if (reason == Reason::NoFlow) {
            pump.update(now, healthy(now, 0));
        } else if (reason == Reason::SensorFault) {
            auto bad = healthy(now);
            bad.soilValid = false;
            pump.update(now, bad);
        } else {
            pump.failOutput(now);
        }
        CHECK(pump.status().reason == reason && !pump.status().armed);
        expectState(pump, now, "FAULT", "null");
        pump.update(now + 1, healthy(now + 1));
        expectState(pump, now + 1, "FAULT", "null");
        CHECK(!pump.arm());
        CHECK(pump.clearFault(now + 2, healthy(now + 2)));
        expectState(pump, now + 2, "IDLE", "null");
        CHECK(!pump.status().armed);
    }

    PumpController stale(safety);
    CHECK(stale.arm() && stale.start(Source::Manual, 8000, start, healthy(start)) ==
          PumpController::StartResult::Started);
    stale.update(start + 1000, healthy(start + 1000));
    auto inputs = healthy(start + freshness.soilMs);
    inputs.soilAt = start;
    stale.update(start + freshness.soilMs, inputs);
    CHECK(stale.status().reason == Reason::SensorFault);
    expectState(stale, start + freshness.soilMs, "FAULT", "null");

    SensorSnapshotStore sensors;
    sensors.record(SoilMoistureSensor::Reading{2150, 50, true}, start);
    const auto prior = sensors.capture(start + 1, freshness, PumpTelemetryState::RunningManual);
    const auto later = sensors.capture(start + freshness.soilMs, freshness, pumpTelemetryState(stale.status()));
    CHECK(serialize(prior).find(R"("soilRaw":2150,"soilMoisturePercent":50)") != std::string::npos);
    CHECK(serialize(later).find(R"("soilRaw":null,"soilMoisturePercent":null)") != std::string::npos);
    CHECK(serialize(later).find(R"("pumpState":"FAULT","pumpSource":null)") != std::string::npos);
    CHECK(serialize(prior).find(R"("pumpState":"RUNNING","pumpSource":"MANUAL")") != std::string::npos);
    CHECK(sensors.capture(start, freshness).pump == PumpTelemetryState::Idle);
    CHECK(pumpTelemetryState({State::Running, Source::None, Reason::None, true}) == PumpTelemetryState::Fault);
    CHECK(pumpTelemetryState({State::Cooldown, Source::Manual, Reason::None, false}) == PumpTelemetryState::Cooldown);
}
}

void Print::printf(const char* format, ...) {
    char buffer[256];
    va_list arguments;
    va_start(arguments, format);
    std::vsnprintf(buffer, sizeof(buffer), format, arguments);
    va_end(arguments);
    output.append(buffer);
}

int main() {
    stateAndTransitions();
    faultsAndFreshness();
    std::puts("PASS: exact pump JSON, real controller transitions, fault recovery, sensor freshness and periodic scheduling.");
}
