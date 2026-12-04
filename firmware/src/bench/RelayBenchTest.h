#pragma once

#include <stdint.h>
#include "irrigation/PhysicalRelayOutput.h"

class RelayBenchTest {
public:
    bool begin();
    void announceStartup();
    void poll();

private:
    enum class State { Disarmed, Armed, Active, Fault };

    void serviceDeadline(uint32_t now);
    void command(uint32_t now);
    void release(const char* message, uint32_t now, bool timedOut = false);
    void fault(uint32_t now, bool timedOut = false);
    void status();
    void notice(const char* message, bool priority = false);
    void flushNotice();

    PhysicalRelayOutput output_;
    State state_ = State::Disarmed;
    uint32_t startedMs_ = 0;
    uint32_t lastReleaseAttemptMs_ = 0;
    const char* pendingNotice_ = nullptr;
    bool priorityNotice_ = false;
    char line_[12]{};
    uint8_t length_ = 0;
    bool discard_ = false;
};
