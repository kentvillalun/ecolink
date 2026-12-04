#pragma once

#include "RemoteCommandLedger.h"

namespace RemoteCommands {
class VerifiedCommandClock {
public:
    struct Reading {
        uint64_t unixMs;
        uint64_t uptimeMs; // Same time base as millis(), without truncation.
    };

    enum class Status { Verified, Unverified, Discontinuity };
    static constexpr uint64_t maxConfirmationAgeMs = 300000;

    // Only a source that completed synchronization and established UTC trust
    // may call this. The production HTTP/SNTP path does not supply this evidence.
    Status confirmTrustedSync(Reading sync);
    Status sample(Reading now, TimeSample& verified);

private:
    Status observe(Reading now);

    Reading anchor_{};
    Reading previous_{};
    bool confirmed_ = false;
    bool fault_ = false;
};
}
