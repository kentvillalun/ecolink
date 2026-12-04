#include <Arduino.h>
#include <driver/gpio.h>

#include <cassert>
#include <cstdarg>
#include <cstdio>
#include <vector>

#include "irrigation/PumpController.h"
#include "irrigation/PumpOutput.h"
#include "irrigation/PumpSimulation.h"

namespace {
using State = PumpController::State;
using Source = PumpController::Source;
using Reason = PumpController::Reason;
using StartResult = PumpController::StartResult;
constexpr PumpController::Limits limits{15000, 8000, 4000, 5000, 3000};
uint32_t clockMs = 0;
std::vector<int> pinOperations;
bool failLevel = false;
bool failDirection = false;

PumpController::Inputs inputsAt(uint32_t now, uint64_t pulses = 75) {
    return {true, now, true, now, 1000, pulses};
}

void expect(const PumpController& controller, State state, Source source,
            Reason reason = Reason::None, bool armed = true) {
    const auto status = controller.status();
    assert(status.state == state && status.source == source && status.reason == reason && status.armed == armed);
}

void testRequestsAndCooldown() {
    PumpController controller(limits);
    const uint32_t now = UINT32_MAX - 200;
    expect(controller, State::Idle, Source::None, Reason::None, false);
    assert(controller.start(Source::Auto, 0, now, inputsAt(now)) == StartResult::Disarmed);
    assert(controller.arm());
    assert(controller.start(Source::Manual, 0, now, inputsAt(now)) == StartResult::Invalid);
    assert(controller.start(Source::None, 0, now, inputsAt(now)) == StartResult::Invalid);
    assert(controller.start(Source::Manual, 6000, now, inputsAt(now, 0)) == StartResult::Started);
    assert(controller.start(Source::Auto, 0, now, inputsAt(now)) == StartResult::Busy);
    assert(controller.start(Source::Manual, 8000, now, inputsAt(now)) == StartResult::Busy);
    expect(controller, State::Running, Source::Manual);

    for (uint32_t age = 1000; age < 6000; age += 1000) {
        controller.update(now + age, inputsAt(now + age));
    }
    controller.update(now + 5999, inputsAt(now + 5000));
    expect(controller, State::Running, Source::Manual);
    controller.update(now + 6000, inputsAt(now + 6000));
    expect(controller, State::Cooldown, Source::None, Reason::ManualComplete);
    assert(controller.start(Source::Auto, 0, now + 6000, inputsAt(now + 6000)) == StartResult::CoolingDown);
    assert(controller.start(Source::Manual, 6000, now + 6000, {}) == StartResult::SensorUnavailable);
    assert(controller.start(Source::Manual, 6000, now + 6000, inputsAt(now + 6000)) == StartResult::Started);
    controller.stop(now + 6100);
    expect(controller, State::Cooldown, Source::None, Reason::LocalStop);
    controller.update(now + 14099, inputsAt(now + 14099));
    expect(controller, State::Cooldown, Source::None, Reason::LocalStop);
    controller.update(now + 14100, inputsAt(now + 14100));
    expect(controller, State::Idle, Source::None);
    assert(controller.start(Source::Auto, 0, now + 14100, inputsAt(now + 14100)) == StartResult::Started);

    // A reboot constructs a new, disarmed controller and cannot restore the active run.
    PumpController rebooted(limits);
    rebooted.update(now + 14200, inputsAt(now + 14200));
    expect(rebooted, State::Idle, Source::None, Reason::None, false);
}

void testRuntimeLimit() {
    for (const uint32_t duration : {0u, 15000u, 18000u}) {
        PumpController controller(limits);
        const uint32_t now = UINT32_MAX - 4200;
        const auto source = duration == 0 ? Source::Auto : Source::Manual;
        assert(controller.arm());
        assert(controller.start(source, duration, now, inputsAt(now)) == StartResult::Started);
        for (uint32_t age = 1000; age <= 14000; age += 1000) {
            controller.update(now + age, inputsAt(now + age));
        }
        controller.update(now + 14999, inputsAt(now + 14000));
        expect(controller, State::Running, source);
        controller.update(now + 15000, inputsAt(now + 15000));
        if (duration == 15000) {
            expect(controller, State::Cooldown, Source::None, Reason::ManualComplete);
        } else {
            expect(controller, State::Fault, Source::None, Reason::RuntimeLimit, false);
        }
    }

    PumpController late(limits);
    assert(late.arm());
    assert(late.start(Source::Manual, 15000, 0, inputsAt(0)) == StartResult::Started);
    late.update(1000, inputsAt(1000));
    late.update(15001, inputsAt(15001));
    expect(late, State::Fault, Source::None, Reason::RuntimeLimit, false);
}

void testPrimingAndFlowLoss() {
    PumpController controller(limits);
    assert(controller.arm());
    const uint32_t start = UINT32_MAX - 600;
    assert(controller.start(Source::Auto, 0, start, inputsAt(start)) == StartResult::Started);
    controller.update(start + 500, inputsAt(start + 500)); // Window straddles start.
    for (uint32_t age = 1500; age <= 3500; age += 1000) {
        controller.update(start + age, inputsAt(start + age, 0));
    }
    controller.update(start + 3999, inputsAt(start + 3500, 0));
    expect(controller, State::Running, Source::Auto);
    controller.update(start + 4000, inputsAt(start + 3500, 0));
    expect(controller, State::Fault, Source::None, Reason::NoFlow, false);
    assert(!controller.arm());
    assert(!controller.clearFault(start + 4000, {}));
    assert(controller.start(Source::Manual, 6000, start + 4000, inputsAt(start + 4000)) == StartResult::FaultLatched);

    const uint32_t restart = start + 5000;
    controller.update(restart, inputsAt(restart));
    expect(controller, State::Fault, Source::None, Reason::NoFlow, false);
    assert(controller.clearFault(restart, inputsAt(restart, 0)));
    expect(controller, State::Idle, Source::None, Reason::None, false);
    assert(controller.start(Source::Manual, 6000, restart, inputsAt(restart)) == StartResult::Disarmed);
    assert(controller.arm());
    assert(controller.start(Source::Auto, 0, restart, inputsAt(restart)) == StartResult::Started);
    controller.update(restart + 1000, inputsAt(restart + 1000));
    const auto firstZero = inputsAt(restart + 2000, 0);
    controller.update(restart + 2000, firstZero);
    for (uint32_t age = 2001; age < 3000; ++age) {
        controller.update(restart + age, firstZero);
    }
    expect(controller, State::Running, Source::Auto);
    controller.update(restart + 3000, inputsAt(restart + 3000)); // Positive resets streak.
    controller.update(restart + 3999, firstZero); // Out-of-order sample is ignored.
    controller.update(restart + 4000, inputsAt(restart + 4000, 0));
    controller.update(restart + 6000, inputsAt(restart + 6000, 0)); // Gap breaks consecutiveness.
    expect(controller, State::Running, Source::Auto);
    controller.update(restart + 7000, inputsAt(restart + 7000, 0));
    expect(controller, State::Fault, Source::None, Reason::NoFlow, false);

    PumpController noProof(limits);
    assert(noProof.arm());
    assert(noProof.start(Source::Manual, 2000, 0, inputsAt(0, 0)) == StartResult::Started);
    noProof.update(2000, inputsAt(2000, 0));
    expect(noProof, State::Fault, Source::None, Reason::NoFlow, false);
}

void testSensorFaults() {
    for (int failure = 0; failure < 5; ++failure) {
        PumpController controller(limits);
        assert(controller.arm());
        constexpr uint32_t now = 10000;
        auto bad = inputsAt(now, 0);
        switch (failure) {
            case 0: bad.soilValid = false; break;
            case 1: bad.soilAt = now - limits.soilFreshMs; break;
            case 2: bad.flowValid = false; break;
            case 3: bad.flowAt = now - limits.flowFreshMs; break;
            case 4: bad.flowWindowMs = 0; break;
        }
        assert(controller.start(Source::Auto, 0, now, bad) == StartResult::SensorUnavailable);
        assert(controller.start(Source::Manual, 6000, now, bad) == StartResult::SensorUnavailable);
        assert(controller.start(Source::Manual, 6000, now, inputsAt(now, 0)) == StartResult::Started);
        controller.update(now, bad); // Invalid inputs interrupt even the priming grace.
        expect(controller, State::Fault, Source::None, Reason::SensorFault, false);
    }
}

void testPolarity() {
    for (const auto polarity : {PumpOutput::Polarity::ActiveHigh, PumpOutput::Polarity::ActiveLow}) {
        const int off = polarity == PumpOutput::Polarity::ActiveLow ? 1 : 0;
        PumpOutput output(25, polarity);
        pinOperations.clear();
        assert(!output.apply(true));
        assert(output.begin());
        assert(output.apply(true));
        assert(output.apply(true));
        assert(output.apply(false));
        assert((pinOperations == std::vector<int>{off, 2, 1 - off, off}));
        failLevel = true;
        assert(!output.apply(true));
        failLevel = false;
        assert(output.apply(false));
        assert(pinOperations.back() == off);
    }

    PumpOutput unavailable(25, PumpOutput::Polarity::ActiveHigh);
    failDirection = true;
    assert(!unavailable.begin());
    assert(!unavailable.apply(true));
    failDirection = false;
}

void drain(PumpSimulation& pump, const char* command) {
    Serial.input.append(command);
    while (!Serial.input.empty()) {
        const int previous = Serial.reads;
        pump.pollSerial();
        assert(Serial.reads - previous <= 24);
    }
}

void testSerialAndOutput() {
    PumpSimulation pump;
    clockMs = 10000;
    assert(pump.begin());
    assert(pinOperations.back() == 2);
    drain(pump, "auto\r\narm\nmanual 6\r\n");
    assert(Serial.output.find("rejected: disarmed") != std::string::npos);
    assert(Serial.output.find("rejected: control input unavailable") != std::string::npos);
    pump.recordSoil(true, clockMs);
    pump.recordFlow(true, clockMs, 1000, 0);

    const size_t before = pinOperations.size();
    drain(pump, "manual 0\nmanual -1\nmanual 9999999999999999999\n");
    drain(pump, "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaauto\n");
    assert(pinOperations.size() == before);
    assert(Serial.output.find("oversized command rejected") != std::string::npos);

    drain(pump, "manual 6\r\nauto\nstatus\n");
    assert(pinOperations.back() == 1);
    assert(Serial.output.find("Pump sim RUNNING source=MANUAL") != std::string::npos);
    assert(Serial.output.find("rejected: already running") != std::string::npos);
    drain(pump, "stop\r");
    assert(pinOperations.back() == 0);
    drain(pump, "auto\n");
    assert(Serial.output.find("rejected: cooldown") != std::string::npos);
    failLevel = true;
    drain(pump, "manual 6\n");
    failLevel = false;
    pump.tick();
    assert(pinOperations.back() == 0);
    assert(Serial.output.find("Pump sim FAULT source=null armed=no reason=OUTPUT_FAULT") != std::string::npos);
    drain(pump, "clear\nmanual 6\n");
    assert(pinOperations.back() == 0);
    assert(Serial.output.find("Pump sim IDLE source=null armed=no") != std::string::npos);
    for (size_t i = 0; i < Serial.output.size(); ++i) {
        if (Serial.output[i] == '\n') {
            assert(i > 0 && Serial.output[i - 1] == '\r');
        }
    }
}
}

MockSerial Serial;
uint32_t millis() { return clockMs; }
int gpio_set_level(gpio_num_t pin, uint32_t level) {
    assert(pin == GPIO_NUM_25 && level <= 1);
    if (failLevel) {
        return -1;
    }
    pinOperations.push_back(level);
    return ESP_OK;
}
int gpio_set_direction(gpio_num_t pin, int mode) {
    assert(pin == GPIO_NUM_25 && mode == GPIO_MODE_OUTPUT);
    pinOperations.push_back(2);
    return failDirection ? -1 : ESP_OK;
}
int MockSerial::available() const { return static_cast<int>(input.size()); }
int MockSerial::read() {
    const int byte = input.front();
    input.erase(0, 1);
    ++reads;
    return byte;
}
void MockSerial::println(const char* message) { output.append(message).append("\r\n"); }
void MockSerial::printf(const char* format, ...) {
    char text[192];
    va_list args;
    va_start(args, format);
    const int written = std::vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    assert(written >= 0 && static_cast<size_t>(written) < sizeof(text));
    output.append(text, written);
}

int main() {
    testRequestsAndCooldown();
    testRuntimeLimit();
    testPrimingAndFlowLoss();
    testSensorFaults();
    testPolarity();
    testSerialAndOutput();
    std::puts("PASS: pump transitions, interlocks, timing rollover, flow window accounting, GPIO and serial simulation.");
}
