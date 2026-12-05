#pragma once

#include <stddef.h>
#include <stdint.h>
#include <atomic>

#include "DeviceApiResponse.h"

struct TelemetryEndpoint {
    const char* host;
    uint16_t port;
    bool https;
    bool allowPlainHttpForTest;
    const char* deviceKey;
    const char* trustedCaPem;
};

enum class TelemetryOutcome {
    Success, NetworkError, TlsError, Malformed, AuthenticationRejected, RateLimited,
    ServerError, Rejected, Superseded
};

struct TelemetryDispatchGuard {
    const std::atomic<uint32_t>* latestPumpRevision;
    uint32_t expectedPumpRevision;

    bool current() const {
        return !latestPumpRevision ||
               latestPumpRevision->load(std::memory_order_acquire) == expectedPumpRevision;
    }
};

struct TelemetryResult {
    TelemetryOutcome outcome;
    unsigned status;
    uint32_t retryAfterMs;
    bool hasConfiguration;
    DeviceApi::Configuration configuration;

    TelemetryResult(TelemetryOutcome outcome = TelemetryOutcome::NetworkError, unsigned status = 0,
                    uint32_t retryAfterMs = 0, const DeviceApi::Configuration* config = nullptr)
        : outcome(outcome), status(status), retryAfterMs(retryAfterMs),
          hasConfiguration(outcome == TelemetryOutcome::Success && config != nullptr),
          configuration(hasConfiguration ? *config : DeviceApi::Configuration{}) {}
};

bool validTelemetryEndpoint(const TelemetryEndpoint& endpoint);
TelemetryResult postTelemetry(const TelemetryEndpoint& endpoint, const char* body, size_t length,
                              TelemetryDispatchGuard dispatch = {nullptr, 0});
// Posts one finished watering to /device/events.
TelemetryResult postWateringEvent(const TelemetryEndpoint& endpoint, const char* body, size_t length);
