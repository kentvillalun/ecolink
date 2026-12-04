#pragma once

#include <stddef.h>
#include <stdint.h>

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
    ServerError, Rejected
};

struct TelemetryResult {
    TelemetryOutcome outcome;
    unsigned status;
    uint32_t retryAfterMs;
};

bool validTelemetryEndpoint(const TelemetryEndpoint& endpoint);
TelemetryResult postTelemetry(const TelemetryEndpoint& endpoint, const char* body, size_t length);
