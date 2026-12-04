#include <Arduino.h>
#include <driver/gpio.h>
#include <driver/pcnt.h>
#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <thread>
#include <utility>

#include "irrigation/IrrigationConfigManager.h"
#include "irrigation/PumpSimulation.h"
#include "network/DeviceConfigurationMailbox.h"
#include "telemetry/SensorSnapshot.h"

#define CHECK(condition) do { \
    if (!(condition)) { \
        std::fprintf(stderr, "line %d: %s\n", __LINE__, #condition); \
        std::exit(1); \
    } \
} while (false)

namespace {
using Result = IrrigationConfigManager::StageResult;
using State = PumpController::State;
using Reason = PumpController::Reason;
using Source = PumpController::Source;
using Request = PumpController::StartResult;
constexpr PumpController::Limits safety{15000, 8000, 4000, 5000, 3000};
constexpr SensorFreshnessLimits freshness{5000, 6000, 3000};

uint32_t nowMs = 0;
uint32_t led = 0;
int adc = 2200;
int16_t counter = 0;
bool counterReads = true;

DeviceApi::Configuration settings(uint8_t start = 40, uint8_t stop = 65,
                                 uint32_t runtime = 12, uint32_t cooldown = 10) {
    DeviceApi::Configuration value;
    value.startThresholdPercent = start;
    value.stopThresholdPercent = stop;
    value.runtimeLimitSeconds = runtime;
    value.cooldownSeconds = cooldown;
    return value;
}

void calibrate(DeviceApi::Configuration& value, uint16_t dry, uint16_t wet, double flow) {
    value.soilDryRaw.hasValue = value.soilWetRaw.hasValue = value.pulsesPerLitre.hasValue = true;
    value.soilDryRaw.value = dry;
    value.soilWetRaw.value = wet;
    value.pulsesPerLitre.value = flow;
}

PumpController::Inputs healthy(uint32_t now) { return {true, now, true, now, 1000, 75}; }

void configurationValidation() {
    IrrigationConfigManager manager;
    PumpController pump(safety);
    const auto& defaults = manager.defaults();
    CHECK(defaults.startPercent == 30 && defaults.stopPercent == 60);
    CHECK(defaults.runtimeMs == 15000 && defaults.cooldownMs == 8000);
    CHECK(defaults.dryRaw == 3000 && defaults.wetRaw == 1200 && defaults.pulsesPerLitre == 450.0);
    CHECK(!manager.pending() && !manager.applyPending(pump));

    auto selected = settings();
    calibrate(selected, 3200, 1300, 500);
    CHECK(manager.stage(selected) == Result::Staged);
    CHECK(manager.stage(selected) == Result::Unchanged && manager.pending());
    for (const auto& invalid : {settings(30, 30), settings(60, 30), settings(99, 101), settings(30, 60, 0),
                                settings(30, 60, 4), settings(30, 60, UINT32_MAX),
                                settings(30, 60, 12, UINT32_MAX)}) {
        CHECK(manager.stage(invalid) == Result::Invalid);
    }
    auto incomplete = selected;
    incomplete.soilWetRaw.hasValue = false;
    CHECK(manager.stage(incomplete) == Result::Invalid);
    incomplete = selected;
    incomplete.soilDryRaw.hasValue = false;
    CHECK(manager.stage(incomplete) == Result::Invalid);
    for (const auto& endpoints : {std::pair<int, int>{4001, 1000}, {1000, 99}, {1399, 1000}, {1000, 1300}}) {
        auto invalid = selected;
        calibrate(invalid, endpoints.first, endpoints.second, 500);
        CHECK(manager.stage(invalid) == Result::Invalid);
    }
    for (double flow : {0.0, 224.9, 650.1, -1.0, std::numeric_limits<double>::quiet_NaN(),
                        std::numeric_limits<double>::infinity()}) {
        auto invalid = selected;
        invalid.pulsesPerLitre.value = flow;
        CHECK(manager.stage(invalid) == Result::Invalid);
    }

    CHECK(manager.active().startPercent == defaults.startPercent && manager.active().dryRaw == defaults.dryRaw);
    CHECK(manager.pending()->startPercent == 40 && manager.pending()->stopPercent == 65);
    CHECK(manager.applyPending(pump) && !manager.pending());
    const auto& active = manager.active();
    CHECK(active.startPercent == 40 && active.stopPercent == 65);
    CHECK(active.runtimeMs == 12000 && active.cooldownMs == 10000);
    CHECK(active.dryRaw == 3200 && active.wetRaw == 1300 && active.pulsesPerLitre == 500);
    CHECK(pump.status().state == State::Idle && !pump.status().armed);
    CHECK(manager.stage(selected) == Result::Unchanged && !manager.applyPending(pump));
    CHECK(manager.stage(settings(10)) == Result::Staged);
    CHECK(manager.stage(selected) == Result::Unchanged && !manager.pending());

    auto atBounds = settings(0, 100, 480, DeviceApi::maxDurationSeconds);
    calibrate(atBounds, 500, 100, 225);
    CHECK(manager.stage(atBounds) == Result::Staged && manager.applyPending(pump));
    CHECK(active.startPercent == 0 && active.stopPercent == 100 && active.runtimeMs == 15000);
    CHECK(active.cooldownMs == 2147483000u && active.dryRaw == 500 && active.wetRaw == 100 &&
          active.pulsesPerLitre == 225);
    calibrate(atBounds, 4000, 3600, 650);
    CHECK(manager.stage(atBounds) == Result::Staged && manager.applyPending(pump));
    CHECK(active.dryRaw == 4000 && active.wetRaw == 3600 && active.pulsesPerLitre == 650);
    CHECK(manager.stage(settings(0, 100, 480, 0)) == Result::Staged && manager.applyPending(pump));
    CHECK(active.cooldownMs == 8000 && active.dryRaw == 3000 && active.wetRaw == 1200 &&
          active.pulsesPerLitre == 450);
    CHECK(manager.stage(settings(0, 100, 90, 7)) == Result::Unchanged);
    CHECK(manager.stage(settings(101, 100)) == Result::Invalid && active.startPercent == 0);
    CHECK(!pump.setIdleTiming(16000, 8000) && !pump.setIdleTiming(15000, 7999));
    CHECK(!pump.setIdleTiming(4000, 8000) && !pump.setIdleTiming(10000, UINT32_MAX));
}

void freezeTimingAndFault() {
    IrrigationConfigManager manager;
    PumpController pump(safety);
    const uint32_t boot = UINT32_MAX - 2500;
    CHECK(manager.stage(settings(40, 65, 5, 0)) == Result::Staged && manager.applyPending(pump));
    CHECK(pump.arm() && pump.start(Source::Auto, 0, boot, healthy(boot)) == Request::Started);
    CHECK(manager.stage(settings(40, 70, 12, 10)) == Result::Staged);
    CHECK(!manager.applyPending(pump) && manager.active().runtimeMs == 5000);
    for (uint32_t ms = 1000; ms < 5000; ms += 1000) pump.update(boot + ms, healthy(boot + ms));
    pump.update(boot + 5000, healthy(boot + 5000));
    CHECK(pump.status().state == State::Fault && pump.status().reason == Reason::RuntimeLimit);
    CHECK(!manager.applyPending(pump) && manager.pending() && !pump.status().armed);
    CHECK(pump.clearFault(boot + 5001, healthy(boot + 5001)));
    CHECK(manager.applyPending(pump) && manager.active().runtimeMs == 12000);
    CHECK(!pump.status().armed && pump.arm());

    const uint32_t start = boot + 6000;
    CHECK(pump.start(Source::Manual, 5000, start, healthy(start)) == Request::Started);
    for (uint32_t ms = 1000; ms <= 5000; ms += 1000) pump.update(start + ms, healthy(start + ms));
    CHECK(pump.status().state == State::Cooldown && pump.status().reason == Reason::ManualComplete);
    CHECK(manager.stage(settings(30, 60, 15, 9)) == Result::Staged && !manager.applyPending(pump));
    pump.update(start + 14999, healthy(start + 14999));
    CHECK(pump.status().state == State::Cooldown && !manager.applyPending(pump));
    pump.update(start + 15000, healthy(start + 15000));
    CHECK(manager.applyPending(pump) && manager.active().cooldownMs == 9000);
}

void mailboxConcurrency() {
    DeviceApi::ConfigurationMailbox mailbox;
    DeviceApi::Configuration next;
    CHECK(!mailbox.take(next));
    CHECK(mailbox.offer(settings(33)) && mailbox.offer(settings(34)));
    CHECK(mailbox.take(next) && next.startThresholdPercent == 34 && !mailbox.take(next));

    constexpr uint32_t final = 20000;
    std::atomic<bool> done{false};
    std::thread worker([&] {
        for (uint32_t n = 1; n <= final; ++n) {
            auto sent = settings(n % 100, 100, n, n * 2);
            calibrate(sent, 3200, 1300, 450 + n % 100);
            while (!mailbox.offer(sent)) std::this_thread::yield();
        }
        done.store(true, std::memory_order_release);
    });
    uint32_t latest = 0;
    const auto receive = [&] {
        if (!mailbox.take(next)) return;
        CHECK(next.runtimeLimitSeconds > latest);
        latest = next.runtimeLimitSeconds;
        CHECK(next.startThresholdPercent == latest % 100 && next.cooldownSeconds == latest * 2);
        CHECK(next.soilDryRaw.hasValue && next.soilDryRaw.value == 3200);
        CHECK(next.soilWetRaw.hasValue && next.soilWetRaw.value == 1300);
        CHECK(next.pulsesPerLitre.hasValue && next.pulsesPerLitre.value == 450 + latest % 100);
    };
    while (!done.load(std::memory_order_acquire)) receive();
    worker.join();
    receive();
    CHECK(latest == final);
}

void serialCommand(PumpSimulation& sim, const char* command) {
    Serial.input.append(command).append("\n");
    while (Serial.available()) sim.pollSerial();
}

void flowCalibrationWithMissingBaseline() {
    WaterFlowSensor flow(26, 1000, 450);
    WaterFlowSensor::Reading reading{};
    CHECK(flow.begin());
    counterReads = false;
    flow.reconfigureCalibration(nowMs, 500);
    counterReads = true;
    counter = 500;
    nowMs += 1000;
    CHECK(flow.update(nowMs, reading) && !reading.pulsesValid && !reading.flowValid && !reading.volumeValid);
    counter = 1000;
    nowMs += 1000;
    CHECK(flow.update(nowMs, reading) && reading.pulsesValid && reading.flowValid && !reading.volumeValid);
    CHECK(reading.pulses == 500 && reading.flowRateLpm == 60);
}

void simulationIntegration() {
    PumpSimulation sim;
    SoilMoistureSensor soil(34, 250, 3000, 1200, {100, 4000});
    WaterFlowSensor flow(26, 1000, 450);
    SensorSnapshotStore snapshots;
    SoilMoistureSensor::Reading moisture{};
    WaterFlowSensor::Reading volume{};
    CHECK(sim.begin() && flow.begin());
    CHECK(sim.telemetryState() == PumpTelemetryState::Idle);
    soil.begin(nowMs);

    // Seven old ADC samples and a partial PCNT window must be discarded.
    for (int step = 0; step < 7; ++step) {
        nowMs += 250;
        CHECK(!soil.update(nowMs, moisture));
    }
    snapshots.record(SoilMoistureSensor::Reading{2200, 44.4f, true}, nowMs);
    counter = 450;
    CHECK(flow.update(nowMs, volume));
    snapshots.record(volume);
    counter = 700;

    serialCommand(sim, "config demo");
    sim.applyPendingConfiguration(nowMs, soil, flow, snapshots);
    CHECK(led == 0 && sim.usesConfiguredSoilCalibration() && sim.usesConfiguredFlowCalibration());
    CHECK(Serial.output.find("config start=40 stop=65 runtimeMs=12000 cooldownMs=10000") != std::string::npos);
    CHECK(snapshots.capture(nowMs, freshness).soilRaw.status == MeasurementStatus::Unavailable);
    CHECK(snapshots.capture(nowMs, freshness).flowRateLpm.status == MeasurementStatus::Unavailable);

    counter = 1200;
    adc = 2250;
    for (int step = 0; step < 8; ++step) {
        nowMs += 250;
        CHECK(soil.update(nowMs, moisture) == (step == 7));
        if (step == 3) {
            CHECK(flow.update(nowMs, volume) && volume.pulses == 500 && volume.totalLitres == 1);
            sim.recordFlow(true, nowMs, volume.elapsedMs, volume.pulses);
        }
    }
    CHECK(moisture.raw == 2250 && moisture.percent == 50.0f && moisture.valid);
    sim.recordSoil(moisture.percent, true, nowMs);
    sim.evaluateAutomatic();
    CHECK(led == 0 && Serial.output.find("source=MANUAL") == std::string::npos);

    serialCommand(sim, "arm");
    const auto sample = [&](float percent) {
        nowMs += 1000;
        sim.recordSoil(percent, true, nowMs);
        sim.recordFlow(true, nowMs, 1000, 75);
        sim.evaluateAutomatic();
    };
    sample(40);
    sample(39);
    serialCommand(sim, "config demo");
    sim.applyPendingConfiguration(nowMs, soil, flow, snapshots);
    sample(39);
    CHECK(led == 0);
    sample(39);
    CHECK(led == 1);
    CHECK(sim.telemetryState() == PumpTelemetryState::RunningAuto);
    sample(64);
    CHECK(led == 1);

    serialCommand(sim, "config defaults");
    sim.applyPendingConfiguration(nowMs, soil, flow, snapshots);
    CHECK(sim.usesConfiguredFlowCalibration() && led == 1);
    CHECK(sim.telemetryState() == PumpTelemetryState::RunningAuto);
    sample(65);
    CHECK(led == 0 && sim.usesConfiguredFlowCalibration());
    CHECK(sim.telemetryState() == PumpTelemetryState::Cooldown);
    CHECK(Serial.output.find("reason=TARGET_REACHED") != std::string::npos);
    nowMs += 9999;
    sim.tick();
    sim.applyPendingConfiguration(nowMs, soil, flow, snapshots);
    CHECK(sim.usesConfiguredFlowCalibration());
    ++nowMs;
    sim.tick();
    sim.applyPendingConfiguration(nowMs, soil, flow, snapshots);
    CHECK(!sim.usesConfiguredSoilCalibration() && !sim.usesConfiguredFlowCalibration());
    CHECK(sim.telemetryState() == PumpTelemetryState::Idle);

    CHECK(DeviceApi::configurationMailbox().offer(settings(0, 60)));
    sim.applyPendingConfiguration(nowMs, soil, flow, snapshots);
    for (int i = 0; i < 4; ++i) sample(0);
    CHECK(led == 0); // A zero start threshold disables automatic irrigation only.
    serialCommand(sim, "manual 5");
    CHECK(led == 1);
    CHECK(sim.telemetryState() == PumpTelemetryState::RunningManual);
    ++nowMs;
    sim.recordSoil(0, false, nowMs);
    CHECK(led == 0 && Serial.output.find("reason=SENSOR_FAULT") != std::string::npos);
    CHECK(sim.telemetryState() == PumpTelemetryState::Fault);
    serialCommand(sim, "config demo");
    sim.applyPendingConfiguration(nowMs, soil, flow, snapshots);
    CHECK(!sim.usesConfiguredFlowCalibration());
    sample(20);
    serialCommand(sim, "clear");
    sim.applyPendingConfiguration(nowMs, soil, flow, snapshots);
    for (int i = 0; i < 4; ++i) sample(20);
    CHECK(led == 0 && sim.usesConfiguredFlowCalibration());

    serialCommand(sim, "arm");
    sample(35);
    sample(35);
    auto changed = settings(41, 66);
    calibrate(changed, 3200, 1300, 500);
    CHECK(DeviceApi::configurationMailbox().offer(changed));
    sim.applyPendingConfiguration(nowMs, soil, flow, snapshots);
    sample(35);
    sample(35);
    CHECK(led == 0);
    sample(35);
    CHECK(led == 1);
    serialCommand(sim, "stop");
    CHECK(led == 0);
}
}

MockSerial Serial;
uint32_t millis() { return nowMs; }
int MockSerial::available() const { return static_cast<int>(input.size()); }
int MockSerial::read() {
    const int character = input.front();
    input.erase(0, 1);
    return character;
}
void MockSerial::println(const char* message) { output.append(message).append("\r\n"); }
void MockSerial::printf(const char* format, ...) {
    char buffer[256];
    va_list arguments;
    va_start(arguments, format);
    std::vsnprintf(buffer, sizeof(buffer), format, arguments);
    va_end(arguments);
    output.append(buffer);
}
int gpio_set_level(gpio_num_t pin, uint32_t level) { CHECK(pin == GPIO_NUM_25); led = level; return ESP_OK; }
int gpio_set_direction(gpio_num_t pin, int mode) { CHECK(pin == GPIO_NUM_25 && mode == GPIO_MODE_OUTPUT); return ESP_OK; }
int pcnt_unit_config(const pcnt_config_t* config) { CHECK(config->pulse_gpio_num == 26); return ESP_OK; }
int pcnt_counter_pause(pcnt_unit_t) { return ESP_OK; }
int pcnt_counter_resume(pcnt_unit_t) { return ESP_OK; }
int pcnt_set_filter_value(pcnt_unit_t, uint16_t) { return ESP_OK; }
int pcnt_filter_enable(pcnt_unit_t) { return ESP_OK; }
int pcnt_counter_clear(pcnt_unit_t) { counter = 0; return ESP_OK; }
int pcnt_get_counter_value(pcnt_unit_t, int16_t* value) { *value = counter; return counterReads ? ESP_OK : -1; }
void pinMode(uint8_t pin, int mode) { CHECK(pin == 34 && mode == INPUT); }
void analogSetPinAttenuation(uint8_t pin, int value) { CHECK(pin == 34 && value == ADC_11db); }
int analogRead(uint8_t pin) { CHECK(pin == 34); return adc; }

int main() {
    configurationValidation();
    freezeTimingAndFault();
    mailboxConcurrency();
    simulationIntegration();
    flowCalibrationWithMissingBaseline();
    std::puts("PASS: staged configuration, frozen limits, validation, mailbox concurrency, calibration and simulation.");
}
