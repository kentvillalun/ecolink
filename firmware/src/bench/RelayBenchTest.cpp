#include "RelayBenchTest.h"
#include "PumpSimulationBuild.h"

#ifdef ECOLINK_RELAY_TEST
#include <Arduino.h>
#include <cstring>

namespace {
constexpr uint32_t maxOnMs = 2000;
constexpr uint32_t releaseRetryMs = 50;
constexpr uint8_t serialBytesPerPoll = 24;
constexpr char invalidCommand[] = "Invalid command. Use status, arm, on, off, or disarm.\r\n";
}

bool RelayBenchTest::begin() {
    lastReleaseAttemptMs_ = millis();
    const bool ready = output_.begin();
    state_ = ready ? State::Disarmed : State::Fault;
    return ready;
}

void RelayBenchTest::announceStartup() {
    if (state_ == State::Fault) {
        notice("EcoLink isolated relay test firmware.\r\n"
               "GPIO configuration failure. GPIO 25 unconfirmed. Relay test disarmed.\r\n", true);
    } else {
        notice("EcoLink isolated relay test firmware.\r\n"
               "Relay driver initialized. GPIO 25 released to INPUT.\r\nRelay test disarmed.\r\n", true);
    }
}

void RelayBenchTest::notice(const char* message, bool priority) {
    if (!priorityNotice_ || priority) {
        pendingNotice_ = message;
        priorityNotice_ = priority;
    }
    flushNotice();
}

void RelayBenchTest::flushNotice() {
    if (!pendingNotice_) return;
    const size_t length = std::strlen(pendingNotice_);
    // Never wait for serial transmit space while the test may be active.
    if (Serial.availableForWrite() < static_cast<int>(length)) return;
    Serial.write(reinterpret_cast<const uint8_t*>(pendingNotice_), length);
    pendingNotice_ = nullptr;
    priorityNotice_ = false;
}

void RelayBenchTest::fault(uint32_t now, bool timedOut) {
    state_ = State::Fault;
    lastReleaseAttemptMs_ = now;
    if (timedOut) {
        notice("Timeout: GPIO configuration failure. GPIO 25 unconfirmed. Relay test disarmed.\r\n", true);
    } else if (output_.drive() == PhysicalRelayOutput::Drive::Input) {
        notice("GPIO configuration failure. GPIO 25 released to INPUT. Relay test disarmed.\r\n", true);
    } else {
        notice("GPIO configuration failure. GPIO 25 state unconfirmed. Relay test disarmed.\r\n", true);
    }
}

void RelayBenchTest::release(const char* message, uint32_t now, bool timedOut) {
    if (!output_.release()) {
        fault(now, timedOut);
    } else if (state_ == State::Fault) {
        notice("GPIO 25 released to INPUT. Relay test disarmed; fault latched until reset.\r\n", true);
    } else {
        state_ = State::Disarmed;
        notice(message, true);
    }
}

void RelayBenchTest::serviceDeadline(uint32_t now) {
    if (state_ == State::Active && now - startedMs_ >= maxOnMs) {
        release("Automatic timeout shutdown. GPIO 25 released to INPUT. Relay test disarmed.\r\n", now, true);
    }
    if (state_ == State::Fault && output_.drive() == PhysicalRelayOutput::Drive::Unknown &&
        now - lastReleaseAttemptMs_ >= releaseRetryMs) {
        lastReleaseAttemptMs_ = now;
        if (output_.release()) {
            notice("GPIO 25 released to INPUT. Relay test disarmed; fault latched until reset.\r\n", true);
        }
    }
}

void RelayBenchTest::status() {
    switch (state_) {
        case State::Disarmed:
            notice("Relay test disarmed. GPIO 25 released to INPUT; contacts unverified.\r\n");
            break;
        case State::Armed:
            notice("Relay test armed. GPIO 25 released to INPUT; contacts unverified.\r\n");
            break;
        case State::Active:
            notice("Relay test active. GPIO 25 OUTPUT LOW commanded; contacts unverified.\r\n");
            break;
        case State::Fault:
            if (output_.drive() == PhysicalRelayOutput::Drive::Input) {
                notice("Relay test fault latched. GPIO 25 released to INPUT; contacts unverified.\r\n");
            } else {
                notice("Relay test fault latched. GPIO 25 state unconfirmed; contacts unverified.\r\n");
            }
            break;
    }
}

void RelayBenchTest::command(uint32_t now) {
    if (std::strcmp(line_, "off") == 0) {
        release("GPIO 25 released after OFF to INPUT. Relay test disarmed.\r\n", now);
    } else if (std::strcmp(line_, "disarm") == 0) {
        release("Relay test disarmed. GPIO 25 released to INPUT.\r\n", now);
    } else if (std::strcmp(line_, "status") == 0) {
        status();
    } else if (std::strcmp(line_, "arm") == 0) {
        if (state_ == State::Active || state_ == State::Fault) {
            notice("Arm rejected. Wait for release or reset after a GPIO fault.\r\n");
        } else {
            state_ = State::Armed;
            notice("Relay test armed for one activation.\r\n");
        }
    } else if (std::strcmp(line_, "on") == 0) {
        if (state_ != State::Armed) {
            notice("Activation rejected. A new arm is required; active tests cannot be extended.\r\n");
            return;
        }
        startedMs_ = now;
        if (!output_.activate()) {
            fault(now);
            return;
        }
        state_ = State::Active;
        notice("GPIO 25 OUTPUT LOW commanded for up to two seconds. Relay contacts unverified.\r\n");
    } else {
        notice(invalidCommand);
    }
}

void RelayBenchTest::poll() {
    serviceDeadline(millis());
    flushNotice();
    for (uint8_t i = 0; i < serialBytesPerPoll && Serial.available() > 0; ++i) {
        const uint32_t now = millis();
        serviceDeadline(now);
        const int ch = Serial.read();
        if (ch < 0) return;
        if (ch == '\r' || ch == '\n') {
            if (discard_) {
                notice(invalidCommand);
            } else if (length_) {
                line_[length_] = '\0';
                command(now);
            }
            length_ = 0;
            discard_ = false;
        } else if (!discard_) {
            if (ch < ' ' || ch > '~' || length_ == sizeof(line_) - 1) {
                discard_ = true;
            } else {
                line_[length_++] = static_cast<char>(ch);
            }
        }
    }
}
#endif
