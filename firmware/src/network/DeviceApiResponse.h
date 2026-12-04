#pragma once

#include <stddef.h>
#include <stdint.h>

namespace DeviceApi {
constexpr size_t maxResponseBodyBytes = 1536;
constexpr size_t commandIdLength = 36;
// Keep converted durations within the signed half of the millis() range.
constexpr uint32_t maxDurationSeconds = 2147483;

template <typename T>
struct Nullable {
    bool hasValue = false;
    T value{};
};

struct Configuration {
    uint8_t startThresholdPercent = 0;
    uint8_t stopThresholdPercent = 0;
    uint32_t runtimeLimitSeconds = 0;
    uint32_t cooldownSeconds = 0;
    Nullable<double> pulsesPerLitre;
    Nullable<uint16_t> soilDryRaw;
    Nullable<uint16_t> soilWetRaw;
};

struct ManualCommand {
    char id[commandIdLength + 1]{};
    uint32_t durationSeconds = 0;
    uint64_t expiresAtUnixMs = 0;
};

enum class CommandStatus { None, UnverifiedTime, Current, Expired };

struct DeviceApiResponse {
    Configuration config;
    ManualCommand command;
    CommandStatus commandStatus = CommandStatus::None;
};

struct Clock {
    bool trusted;
    uint64_t unixMs;
};

enum class ParseStatus {
    Valid,
    Oversized,
    MalformedJson,
    MissingField,
    DuplicateField,
    UnexpectedField,
    InvalidEnvelope,
    InvalidConfiguration,
    InvalidCommand,
};

// A failed parse leaves output untouched. A well-formed command can still be
// expired or lack a trusted clock. Current describes expiration only.
ParseStatus parseResponse(const char* body, size_t length, Clock clock, DeviceApiResponse& output);
}
