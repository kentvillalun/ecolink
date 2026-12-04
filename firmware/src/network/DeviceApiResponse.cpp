#include "DeviceApiResponse.h"

#include <cerrno>
#include <cmath>
#include <cstdlib>
#include <cstring>

namespace DeviceApi {
namespace {
constexpr uint32_t adcMaxRaw = 4095;

bool digit(char ch) {
    return ch >= '0' && ch <= '9';
}

int hexDigit(char ch) {
    if (digit(ch)) return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return -1;
}

class Reader {
public:
    Reader(const char* body, size_t length) : next_(body), end_(body + length) {}

    template <size_t N, typename ReadField>
    ParseStatus object(const char* const (&fields)[N], ReadField readField, ParseStatus wrongType) {
        if (!take('{')) return wrongType;
        static_assert(N < 32, "Object presence mask must fit in uint32_t");
        uint32_t seen = 0;
        if (!take('}')) {
            do {
                char key[32];
                if (!string(key) || !take(':')) return ParseStatus::MalformedJson;
                size_t index = 0;
                while (index < N && std::strcmp(key, fields[index]) != 0) ++index;
                if (index == N) return ParseStatus::UnexpectedField;
                const uint32_t bit = uint32_t{1} << index;
                if (seen & bit) return ParseStatus::DuplicateField;
                seen |= bit;
                const ParseStatus status = readField(index);
                if (status != ParseStatus::Valid) return status;
            } while (take(','));
            if (!take('}')) return ParseStatus::MalformedJson;
        }
        return seen == (uint32_t{1} << N) - 1 ? ParseStatus::Valid : ParseStatus::MissingField;
    }

    template <size_t N>
    bool string(char (&value)[N]) {
        if (!take('"')) return false;
        size_t length = 0;
        while (next_ != end_) {
            int ch = static_cast<unsigned char>(*next_++);
            if (ch == '"') {
                value[length] = '\0';
                return true;
            }
            if (ch == '\\') {
                if (next_ == end_) return false;
                ch = static_cast<unsigned char>(*next_++);
                if (ch == 'u') {
                    if (end_ - next_ < 4) return false;
                    ch = 0;
                    for (unsigned i = 0; i < 4; ++i) {
                        const int nibble = hexDigit(*next_++);
                        if (nibble < 0) return false;
                        ch = 16 * ch + nibble;
                    }
                } else if (ch != '"' && ch != '\\' && ch != '/') {
                    return false;
                }
            }
            // Field names, success, UUIDs and UTC timestamps use printable ASCII.
            if (ch < ' ' || ch > '~' || length == N - 1) return false;
            value[length++] = static_cast<char>(ch);
        }
        return false;
    }

    bool nullValue() {
        space();
        if (end_ - next_ < 4 || std::memcmp(next_, "null", 4) != 0) return false;
        next_ += 4;
        return true;
    }

    template <typename T>
    bool unsignedInteger(uint32_t limit, T& value) {
        space();
        if (!digit(peek())) return false;
        uint32_t parsed = 0;
        const bool leadingZero = peek() == '0';
        do {
            const uint32_t d = *next_++ - '0';
            if (parsed > limit / 10 || (parsed == limit / 10 && d > limit % 10)) return false;
            parsed = parsed * 10 + d;
            if (leadingZero && digit(peek())) return false;
        } while (digit(peek()));
        if (peek() == '.' || peek() == 'e' || peek() == 'E') return false;
        value = static_cast<T>(parsed);
        return true;
    }

    bool positiveNumber(double& value) {
        space();
        const char* start = next_;
        if (!digit(peek())) return false;
        if (*next_++ != '0') {
            skipDigits();
        } else if (digit(peek())) {
            return false;
        }
        if (peek() == '.') {
            ++next_;
            if (!skipDigits()) return false;
        }
        if (peek() == 'e' || peek() == 'E') {
            ++next_;
            if (peek() == '+' || peek() == '-') ++next_;
            if (!skipDigits()) return false;
        }
        char number[48]{};
        const size_t length = next_ - start;
        if (length >= sizeof(number)) return false;
        std::memcpy(number, start, length);
        char* end = nullptr;
        errno = 0;
        const double parsed = std::strtod(number, &end);
        if (end != number + length || errno == ERANGE || !std::isfinite(parsed) || parsed <= 0) return false;
        value = parsed;
        return true;
    }

    bool atEnd() {
        space();
        return next_ == end_;
    }

private:
    char peek() const { return next_ == end_ ? '\0' : *next_; }

    void space() {
        while (peek() == ' ' || peek() == '\t' || peek() == '\r' || peek() == '\n') ++next_;
    }

    bool take(char expected) {
        space();
        if (peek() != expected) return false;
        ++next_;
        return true;
    }

    bool skipDigits() {
        const char* start = next_;
        while (digit(peek())) ++next_;
        return next_ != start;
    }

    const char* next_;
    const char* end_;
};

bool readSoilRaw(Reader& reader, Nullable<uint16_t>& raw) {
    if (reader.nullValue()) return true;
    raw.hasValue = reader.unsignedInteger(adcMaxRaw, raw.value);
    return raw.hasValue;
}

ParseStatus readConfig(Reader& reader, Configuration& config) {
    constexpr const char* fields[] = {
        "startThresholdPercent", "stopThresholdPercent", "runtimeLimitSeconds",
        "cooldownSeconds", "pulsesPerLitre", "soilDryRaw", "soilWetRaw"
    };
    const auto invalid = ParseStatus::InvalidConfiguration;
    const auto result = reader.object(fields, [&](size_t index) {
        bool valid = false;
        switch (index) {
            case 0: valid = reader.unsignedInteger(100, config.startThresholdPercent); break;
            case 1: valid = reader.unsignedInteger(100, config.stopThresholdPercent); break;
            case 2: valid = reader.unsignedInteger(maxDurationSeconds, config.runtimeLimitSeconds); break;
            case 3: valid = reader.unsignedInteger(maxDurationSeconds, config.cooldownSeconds); break;
            case 4:
                if (reader.nullValue()) return ParseStatus::Valid;
                config.pulsesPerLitre.hasValue = reader.positiveNumber(config.pulsesPerLitre.value);
                valid = config.pulsesPerLitre.hasValue;
                break;
            case 5: valid = readSoilRaw(reader, config.soilDryRaw); break;
            case 6: valid = readSoilRaw(reader, config.soilWetRaw); break;
        }
        return valid ? ParseStatus::Valid : invalid;
    }, invalid);
    if (result != ParseStatus::Valid) return result;
    if (config.startThresholdPercent >= config.stopThresholdPercent ||
        config.runtimeLimitSeconds == 0 ||
        (config.soilDryRaw.hasValue && config.soilWetRaw.hasValue &&
         config.soilDryRaw.value <= config.soilWetRaw.value)) {
        return invalid;
    }
    return ParseStatus::Valid;
}

bool normalizeUuid(char (&id)[commandIdLength + 1]) {
    uint8_t bytes[commandIdBytes];
    if (!decodeCommandId(id, bytes)) return false;
    for (size_t i = 0; i < commandIdLength; ++i) {
        if (id[i] >= 'A' && id[i] <= 'F') id[i] += 'a' - 'A';
    }
    return true;
}

bool leapYear(unsigned year) {
    return year % 4 == 0 && (year % 100 != 0 || year % 400 == 0);
}

bool decimal(const char* text, size_t length, unsigned& value) {
    value = 0;
    for (size_t i = 0; i < length; ++i) {
        if (!digit(text[i])) return false;
        value = value * 10 + (text[i] - '0');
    }
    return true;
}

uint32_t daysBeforeYear(unsigned year) {
    const unsigned last = year - 1;
    return last * 365 + last / 4 - last / 100 + last / 400;
}

bool utcTimestamp(const char* text, uint64_t& epochMs) {
    const size_t len = std::strlen(text);
    if ((len != 20 && (len < 22 || len > 24)) || text[len - 1] != 'Z' ||
        text[4] != '-' || text[7] != '-' || text[10] != 'T' || text[13] != ':' || text[16] != ':') {
        return false;
    }
    unsigned year, month, day, hour, minute, second;
    if (!decimal(text, 4, year) || !decimal(text + 5, 2, month) ||
        !decimal(text + 8, 2, day) || !decimal(text + 11, 2, hour) ||
        !decimal(text + 14, 2, minute) || !decimal(text + 17, 2, second) ||
        year < 1970 || month < 1 || month > 12 || hour > 23 || minute > 59 || second > 59) {
        return false;
    }
    const unsigned monthDays[] = {31, leapYear(year) ? 29u : 28u, 31, 30, 31, 30,
                                  31, 31, 30, 31, 30, 31};
    if (day < 1 || day > monthDays[month - 1]) return false;
    unsigned millis = 0;
    if (len != 20) {
        if (text[19] != '.' || !decimal(text + 20, len - 21, millis)) return false;
        for (size_t digits = len - 21; digits < 3; ++digits) millis *= 10;
    }
    uint64_t days = daysBeforeYear(year) - daysBeforeYear(1970) + day - 1;
    for (unsigned i = 0; i < month - 1; ++i) days += monthDays[i];
    epochMs = ((days * 24 + hour) * 3600 + minute * 60 + second) * 1000 + millis;
    return true;
}

ParseStatus readCommand(Reader& reader, ManualCommand& command) {
    constexpr const char* fields[] = {"id", "durationSeconds", "expiresAt"};
    const auto invalid = ParseStatus::InvalidCommand;
    return reader.object(fields, [&](size_t index) {
        bool valid = false;
        switch (index) {
            case 0: valid = reader.string(command.id) && normalizeUuid(command.id); break;
            case 1:
                valid = reader.unsignedInteger(maxDurationSeconds, command.durationSeconds) &&
                        command.durationSeconds > 0;
                break;
            case 2: {
                char timestamp[25];
                valid = reader.string(timestamp) && utcTimestamp(timestamp, command.expiresAtUnixMs);
                break;
            }
        }
        return valid ? ParseStatus::Valid : invalid;
    }, invalid);
}
}

bool decodeCommandId(const char (&id)[commandIdLength + 1], uint8_t (&bytes)[commandIdBytes]) {
    if (id[commandIdLength] != '\0') return false;
    unsigned nibbleIndex = 0;
    bool nonzero = false;
    for (size_t i = 0; i < commandIdLength; ++i) {
        if (i == 8 || i == 13 || i == 18 || i == 23) {
            if (id[i] != '-') return false;
            continue;
        }
        const int nibble = hexDigit(id[i]);
        if (nibble < 0) return false;
        if (nibbleIndex % 2 == 0) {
            bytes[nibbleIndex / 2] = static_cast<uint8_t>(nibble << 4);
        } else {
            bytes[nibbleIndex / 2] |= static_cast<uint8_t>(nibble);
        }
        ++nibbleIndex;
        nonzero = nonzero || nibble != 0;
    }
    return nonzero;
}

ParseStatus parseResponse(const char* body, size_t length, Clock clock, DeviceApiResponse& output,
                          ParsedManualCommand* parsedCommand) {
    if (parsedCommand) *parsedCommand = {};
    if (length > maxResponseBodyBytes) return ParseStatus::Oversized;
    if (!body || length == 0) return ParseStatus::MalformedJson;
    constexpr const char* fields[] = {"status", "config", "command"};
    DeviceApiResponse candidate{};
    Reader reader(body, length);
    const auto result = reader.object(fields, [&](size_t index) {
        if (index == 0) {
            char status[8];
            return reader.string(status) && std::strcmp(status, "success") == 0 ?
                   ParseStatus::Valid : ParseStatus::InvalidEnvelope;
        }
        if (index == 1) return readConfig(reader, candidate.config);
        if (reader.nullValue()) return ParseStatus::Valid;
        const auto commandResult = readCommand(reader, candidate.command);
        if (commandResult == ParseStatus::Valid) candidate.commandStatus = CommandStatus::UnverifiedTime;
        return commandResult;
    }, ParseStatus::InvalidEnvelope);
    if (result != ParseStatus::Valid) return result;
    if (!reader.atEnd()) return ParseStatus::MalformedJson;
    if (candidate.commandStatus != CommandStatus::None) {
        if (candidate.command.durationSeconds > candidate.config.runtimeLimitSeconds) {
            return ParseStatus::InvalidCommand;
        }
        if (clock.trusted) {
            candidate.commandStatus = clock.unixMs >= candidate.command.expiresAtUnixMs ?
                                      CommandStatus::Expired : CommandStatus::Current;
        }
    }
    output = candidate;
    if (parsedCommand) {
        parsedCommand->command_ = candidate.command;
        parsedCommand->fromValidResponse_ = true;
    }
    return ParseStatus::Valid;
}
}
