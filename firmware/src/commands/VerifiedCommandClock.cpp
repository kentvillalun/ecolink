#include "VerifiedCommandClock.h"

namespace RemoteCommands {
namespace {
bool usableUtc(uint64_t unixMs) {
    return unixMs >= earliestVerifiedUtcMs && unixMs <= latestVerifiedUtcMs;
}
}

VerifiedCommandClock::Status VerifiedCommandClock::observe(Reading now) {
    if (fault_) return Status::Discontinuity;
    if (!confirmed_) return Status::Unverified;
    if (!usableUtc(now.unixMs) || now.uptimeMs < previous_.uptimeMs || now.unixMs < previous_.unixMs) {
        fault_ = true;
        return Status::Discontinuity;
    }

    const uint64_t elapsed = now.uptimeMs - anchor_.uptimeMs;
    const uint64_t utcElapsed = now.unixMs - anchor_.unixMs;
    const uint64_t drift = elapsed > utcElapsed ? elapsed - utcElapsed : utcElapsed - elapsed;
    if (drift > clockToleranceMs) {
        fault_ = true;
        return Status::Discontinuity;
    }
    previous_ = now;
    return elapsed < maxConfirmationAgeMs ? Status::Verified : Status::Unverified;
}

VerifiedCommandClock::Status VerifiedCommandClock::confirmTrustedSync(Reading sync) {
    if (observe(sync) == Status::Discontinuity) return Status::Discontinuity;
    if (!usableUtc(sync.unixMs)) return Status::Unverified;
    anchor_ = previous_ = sync;
    confirmed_ = true;
    return Status::Verified;
}

VerifiedCommandClock::Status VerifiedCommandClock::sample(Reading now, TimeSample& verified) {
    const Status status = observe(now);
    verified = {status == Status::Verified, now.unixMs, static_cast<uint32_t>(now.uptimeMs)};
    return status;
}
}
