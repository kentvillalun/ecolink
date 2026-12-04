#pragma once

#include <stddef.h>
#include <stdint.h>

namespace DeviceApi {
constexpr size_t maxResponseBodyBytes = 1536;
constexpr size_t commandIdLength = 36;
constexpr size_t commandIdBytes = 16;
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

// A successful full response parse can produce a candidate or an authoritative
// empty result. An initial value is neither.
class ParsedManualCommand {
public:
    bool fromValidResponse() const { return fromValidResponse_; }
    const ManualCommand* get() const { return command_.durationSeconds ? &command_ : nullptr; }

private:
    friend ParseStatus parseResponse(const char*, size_t, Clock, DeviceApiResponse&, ParsedManualCommand*);
    ManualCommand command_{};
    bool fromValidResponse_ = false;
};

// A failed parse leaves output untouched and invalidates any handoff candidate.
// A well-formed command can still be expired or lack a trusted clock.
ParseStatus parseResponse(const char* body, size_t length, Clock clock, DeviceApiResponse& output,
                          ParsedManualCommand* parsedCommand = nullptr);
bool decodeCommandId(const char (&id)[commandIdLength + 1], uint8_t (&bytes)[commandIdBytes]);
}
