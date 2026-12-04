#include <Arduino.h>
#include <driver/gpio.h>

#include <cstdio>
#include <cstdlib>
#include <vector>

#include "bench/RelayBenchTest.h"

void setup();
void loop();
MockRelaySerial Serial;

namespace {
#define CHECK(condition) do { \
    if (!(condition)) { \
        std::fprintf(stderr, "line %d: %s\n", __LINE__, #condition); \
        std::exit(1); \
    } \
} while (false)

enum class Action { InputConfig, LatchLow, OutputEnable, InputFallback, SerialBegin };
std::vector<Action> actions;
uint32_t clockMs = 0;
bool driving = false;
bool latchLow = false;
unsigned failConfig = 0, failLatch = 0, failOutput = 0, failInput = 0;

bool takeFailure(unsigned& remaining) {
    if (!remaining) return false;
    --remaining;
    return true;
}

void contains(const char* message) {
    CHECK(Serial.output.find(message) != std::string::npos);
}

void clearMocks() {
    Serial = {};
    actions.clear();
    clockMs = 0;
    driving = latchLow = false;
    failConfig = failLatch = failOutput = failInput = 0;
}

void send(const char* line) {
    Serial.input += line;
    while (Serial.available()) loop();
}

void send(RelayBenchTest& session, const char* line) {
    Serial.input += line;
    while (Serial.available()) session.poll();
}

void bootAndCommands() {
    clearMocks();
    setup();
    CHECK((actions == std::vector<Action>{Action::InputConfig, Action::SerialBegin}));
    contains("EcoLink isolated relay test firmware.");
    contains("Relay driver initialized. GPIO 25 released to INPUT.");
    contains("Relay test disarmed.");
    CHECK(!driving);

    send("on\r\n");
    contains("Activation rejected.");
    CHECK(!driving && actions.size() == 2);
    send("status\r\n");
    contains("contacts unverified");
    send("arm\r\n");
    contains("Relay test armed for one activation.");
    CHECK(!driving && actions.size() == 2);
    send("on\r\n");
    CHECK((actions == std::vector<Action>{Action::InputConfig, Action::SerialBegin,
                                          Action::LatchLow, Action::OutputEnable}));
    contains("GPIO 25 OUTPUT LOW commanded");
    CHECK(driving && latchLow);
    clockMs = 1999;
    send("on\r\narm\r\n");
    CHECK(driving && actions.size() == 4);
    contains("active tests cannot be extended");
    clockMs = 2000;
    loop();
    CHECK(!driving && actions.back() == Action::InputConfig);
    contains("Automatic timeout shutdown.");
    send("on\n");
    CHECK(!driving);
    send("off\roff\n");
    contains("GPIO 25 released after OFF to INPUT.");
    CHECK(!driving && actions.size() == 7);
    send("arm\non\n");
    CHECK(driving);
    send("off\n");
    CHECK(!driving);
    send("on\n");
    CHECK(!driving);
    send("arm\non\n");
    CHECK(driving);
    send("disarm\non\n");
    CHECK(!driving);
}

void serialAndRestart() {
    clearMocks();
    RelayBenchTest session;
    CHECK(session.begin());
    session.announceStartup();
    send(session, "arm\n");
    send(session, "on unrelated\n");
    send(session, "aaaaaaaaaaaaaaaaaon\n");
    send(session, "\001on\n");
    contains("Invalid command.");
    CHECK(!driving);
    send(session, "on\n");
    CHECK(driving);
    Serial.writeSpace = 0;
    send(session, "off\n");
    CHECK(!driving); // OFF does not wait for serial transmit space.
    Serial.writeSpace = 127;
    session.poll();
    contains("GPIO 25 released after OFF to INPUT.");

    send(session, "arm\non\n");
    CHECK(driving);
    Serial.writeSpace = 0;
    clockMs = 2000;
    Serial.input.assign(128, 'a');
    const unsigned reads = Serial.reads;
    session.poll();
    CHECK(!driving && Serial.reads - reads == 24);
    Serial.writeSpace = 127;
    session.poll();
    contains("Automatic timeout shutdown.");
    Serial.input.clear();
    send(session, "\narm\non\n");
    CHECK(driving);
    RelayBenchTest restarted;
    CHECK(restarted.begin() && !driving);
    send(restarted, "on\n");
    CHECK(!driving);
}

void wrappingDeadline() {
    clearMocks();
    RelayBenchTest session;
    clockMs = UINT32_MAX - 200;
    const uint32_t start = clockMs;
    CHECK(session.begin());
    send(session, "arm\non\n");
    CHECK(driving);
    clockMs = start + 1999;
    send(session, "on\n");
    CHECK(driving);
    clockMs++;
    session.poll();
    CHECK(!driving);
    contains("Automatic timeout shutdown.");
}

void gpioFailures() {
    clearMocks();
    failConfig = 1;
    RelayBenchTest boot;
    CHECK(!boot.begin());
    boot.announceStartup();
    CHECK((actions == std::vector<Action>{Action::InputConfig, Action::InputFallback}));
    contains("GPIO configuration failure");
    send(boot, "arm\non\n");
    CHECK(!driving && actions.size() == 2);
    clockMs = 50;
    boot.poll();
    contains("fault latched until reset.");
    CHECK(!driving && actions.back() == Action::InputConfig);
    send(boot, "arm\non\n");
    CHECK(!driving);

    clearMocks();
    RelayBenchTest failedLatch;
    CHECK(failedLatch.begin());
    failLatch = 1;
    send(failedLatch, "arm\non\n");
    CHECK((actions == std::vector<Action>{Action::InputConfig, Action::LatchLow, Action::InputConfig}));
    contains("GPIO configuration failure. GPIO 25 released to INPUT.");
    CHECK(!driving);

    clearMocks();
    RelayBenchTest failedEnable;
    CHECK(failedEnable.begin());
    failOutput = 1;
    send(failedEnable, "arm\non\n");
    CHECK((actions == std::vector<Action>{Action::InputConfig, Action::LatchLow, Action::OutputEnable,
                                          Action::InputConfig}));
    CHECK(!driving);

    clearMocks();
    RelayBenchTest failedOff;
    CHECK(failedOff.begin());
    send(failedOff, "arm\non\n");
    CHECK(driving);
    failConfig = failInput = 2;
    send(failedOff, "off\n");
    contains("GPIO 25 state unconfirmed.");
    CHECK(driving && actions.back() == Action::InputFallback);
    clockMs = 49;
    failedOff.poll();
    CHECK(failConfig == 1 && failInput == 1);
    clockMs = 50;
    failedOff.poll();
    CHECK(driving && failConfig == 0 && failInput == 0);
    clockMs = 100;
    failedOff.poll();
    CHECK(!driving);
    send(failedOff, "off\narm\non\n");
    CHECK(!driving);

    clearMocks();
    RelayBenchTest failedTimeout;
    CHECK(failedTimeout.begin());
    send(failedTimeout, "arm\non\n");
    failConfig = failInput = 1;
    clockMs = 2000;
    failedTimeout.poll();
    CHECK(driving);
    contains("Timeout: GPIO configuration failure. GPIO 25 unconfirmed.");
    send(failedTimeout, "off\n");
    CHECK(!driving);
}
}

void MockRelaySerial::begin(unsigned long baud) {
    CHECK(baud == 115200 && !driving);
    actions.push_back(Action::SerialBegin);
}
int MockRelaySerial::available() const { return static_cast<int>(input.size()); }
int MockRelaySerial::availableForWrite() const { return writeSpace; }
int MockRelaySerial::read() {
    const unsigned char ch = input.front();
    input.erase(0, 1);
    ++reads;
    return ch;
}
size_t MockRelaySerial::write(const uint8_t* buffer, size_t length) {
    CHECK(length <= static_cast<size_t>(writeSpace));
    output.append(reinterpret_cast<const char*>(buffer), length);
    return length;
}
uint32_t millis() { return clockMs; }

int gpio_config(const gpio_config_t* config) {
    CHECK(config->pin_bit_mask == (uint64_t{1} << 25));
    CHECK(config->mode == GPIO_MODE_INPUT && config->intr_type == GPIO_INTR_DISABLE);
    CHECK(config->pull_up_en == GPIO_PULLUP_DISABLE && config->pull_down_en == GPIO_PULLDOWN_DISABLE);
    actions.push_back(Action::InputConfig);
    if (takeFailure(failConfig)) return -1;
    driving = false;
    return ESP_OK;
}

int gpio_set_level(gpio_num_t pin, uint32_t level) {
    CHECK(pin == GPIO_NUM_25 && level == 0 && !driving);
    actions.push_back(Action::LatchLow);
    if (takeFailure(failLatch)) return -1;
    latchLow = true;
    return ESP_OK;
}

int gpio_set_direction(gpio_num_t pin, int mode) {
    CHECK(pin == GPIO_NUM_25);
    if (mode == GPIO_MODE_OUTPUT) {
        CHECK(latchLow && !driving);
        actions.push_back(Action::OutputEnable);
        driving = true; // A failed enable may have partially changed the pad.
        return takeFailure(failOutput) ? -1 : ESP_OK;
    }
    CHECK(mode == GPIO_MODE_INPUT);
    actions.push_back(Action::InputFallback);
    if (takeFailure(failInput)) return -1;
    driving = false;
    return ESP_OK;
}

int main() {
    bootAndCommands();
    serialAndRestart();
    wrappingDeadline();
    gpioFailures();
    std::puts("PASS: isolated relay startup, LOW-before-output, one-shot commands, timed INPUT release, and fault recovery.");
}
