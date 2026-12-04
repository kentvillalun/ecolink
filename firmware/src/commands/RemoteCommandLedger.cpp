#include "RemoteCommandLedger.h"

#include <cstring>

namespace RemoteCommands {
namespace {
constexpr uint8_t magic[] = {'E', 'C', 'L', 'G'};
constexpr uint8_t version = 1;
constexpr size_t checksumOffset = ledgerBytes - sizeof(uint32_t);
constexpr uint32_t halfMillisRange = uint32_t{1} << 31;
static_assert(commandCapacity <= UINT8_MAX && headerBytes == 16, "Ledger header layout changed");

bool zeroBytes(const uint8_t* bytes, size_t count) {
    for (size_t i = 0; i < count; ++i) {
        if (bytes[i] != 0) return false;
    }
    return true;
}

bool supportedTime(uint64_t time) {
    return time >= earliestVerifiedUtcMs && time <= latestVerifiedUtcMs;
}

bool supportedDuration(uint32_t seconds) {
    return seconds > 0 && seconds <= DeviceApi::maxDurationSeconds;
}

template <typename T>
void writeLE(uint8_t* out, T value) {
    for (size_t i = 0; i < sizeof(T); ++i) {
        out[i] = static_cast<uint8_t>(value >> (i * 8));
    }
}

template <typename T>
T readLE(const uint8_t* in) {
    T value = 0;
    for (size_t i = 0; i < sizeof(T); ++i) {
        value |= static_cast<T>(in[i]) << (i * 8);
    }
    return value;
}

uint32_t checksum(const uint8_t* bytes) {
    uint32_t crc = UINT32_MAX;
    for (size_t i = 0; i < checksumOffset; ++i) {
        crc ^= bytes[i];
        for (unsigned bit = 0; bit < 8; ++bit) {
            crc = (crc >> 1) ^ ((crc & 1u) ? 0xedb88320u : 0u);
        }
    }
    return crc ^ UINT32_MAX;
}
}

LedgerImage Ledger::encode(const State& state) {
    LedgerImage image;
    std::memcpy(image.bytes, magic, sizeof(magic));
    image.bytes[4] = version;
    image.bytes[5] = state.count;
    writeLE(image.bytes + 8, state.verifiedThroughUnixMs);
    for (uint8_t i = 0; i < state.count; ++i) {
        const auto& record = state.records[i];
        uint8_t* bytes = image.bytes + headerBytes + i * recordBytes;
        std::memcpy(bytes, record.id, sizeof(record.id));
        writeLE(bytes + DeviceApi::commandIdBytes, record.expiresAtUnixMs);
        writeLE(bytes + DeviceApi::commandIdBytes + sizeof(uint64_t), record.durationSeconds);
    }
    writeLE(image.bytes + checksumOffset, checksum(image.bytes));
    return image;
}

Health Ledger::decode(const LedgerImage& image, State& state) {
    if (std::memcmp(image.bytes, magic, sizeof(magic)) != 0) return Health::Corrupt;
    if (image.bytes[4] != version) return Health::UnsupportedVersion;
    if (readLE<uint32_t>(image.bytes + checksumOffset) != checksum(image.bytes) ||
        image.bytes[5] > commandCapacity || !zeroBytes(image.bytes + 6, 2)) {
        return Health::Corrupt;
    }
    state.count = image.bytes[5];
    state.verifiedThroughUnixMs = readLE<uint64_t>(image.bytes + 8);
    if (!supportedTime(state.verifiedThroughUnixMs) && (state.verifiedThroughUnixMs || state.count)) {
        return Health::Corrupt;
    }
    for (uint8_t i = 0; i < state.count; ++i) {
        auto& record = state.records[i];
        const uint8_t* bytes = image.bytes + headerBytes + i * recordBytes;
        std::memcpy(record.id, bytes, sizeof(record.id));
        record.expiresAtUnixMs = readLE<uint64_t>(bytes + DeviceApi::commandIdBytes);
        record.durationSeconds = readLE<uint32_t>(bytes + DeviceApi::commandIdBytes + sizeof(uint64_t));
        if (zeroBytes(record.id, sizeof(record.id)) || !supportedDuration(record.durationSeconds) ||
            !supportedTime(record.expiresAtUnixMs) || record.expiresAtUnixMs <= state.verifiedThroughUnixMs) {
            return Health::Corrupt;
        }
        for (uint8_t j = 0; j < i; ++j) {
            if (std::memcmp(record.id, state.records[j].id, sizeof(record.id)) == 0) return Health::Corrupt;
        }
    }
    const size_t usedBytes = headerBytes + state.count * recordBytes;
    return zeroBytes(image.bytes + usedBytes, checksumOffset - usedBytes) ? Health::Ready : Health::Corrupt;
}

Health Ledger::begin() {
    if (health_ != Health::Unopened) return health_;
    if (!storage_.begin()) return health_ = Health::StorageFailure;
    LedgerImage image;
    switch (storage_.read(image)) {
        case ReadStatus::Found: return health_ = decode(image, active_);
        case ReadStatus::Missing: return health_ = Health::Unprovisioned;
        case ReadStatus::InvalidSize: return health_ = Health::Corrupt;
        case ReadStatus::Failed: return health_ = Health::StorageFailure;
    }
    return health_ = Health::StorageFailure;
}

Health Ledger::provisionNewDevice() {
    if (health_ != Health::Unprovisioned) return health_;
    LedgerImage image;
    if (storage_.read(image) != ReadStatus::Missing) return health_ = Health::StorageFailure;
    const State empty;
    persist(empty);
    return health_;
}

bool Ledger::persist(const State& next) {
    const LedgerImage expected = encode(next);
    LedgerImage readBack;
    if (!storage_.write(expected) || storage_.read(readBack) != ReadStatus::Found ||
        std::memcmp(expected.bytes, readBack.bytes, ledgerBytes) != 0) {
        health_ = Health::StorageFailure;
        return false;
    }
    active_ = next;
    health_ = Health::Ready;
    return true;
}

Decision Ledger::verifyTime(TimeSample now) {
    if (clockFault_) return Decision::ClockDiscontinuity;
    if (!now.verified || !supportedTime(now.unixMs)) return Decision::UnverifiedTime;
    if (now.unixMs < active_.verifiedThroughUnixMs ||
        (previousTime_.verified && now.unixMs < previousTime_.unixMs)) {
        clockFault_ = true;
        return Decision::ClockDiscontinuity;
    }
    if (previousTime_.verified) {
        const uint32_t elapsed = now.monotonicMs - previousTime_.monotonicMs;
        const uint64_t utcElapsed = now.unixMs - previousTime_.unixMs;
        if (elapsed >= halfMillisRange || utcElapsed > elapsed + clockToleranceMs ||
            utcElapsed + clockToleranceMs < elapsed) {
            clockFault_ = true;
            return Decision::ClockDiscontinuity;
        }
    }
    previousTime_ = now;
    return Decision::Available;
}

Decision Ledger::assess(const DeviceApi::ManualCommand& command, TimeSample now, Record& record) {
    if (health_ != Health::Ready) return Decision::Unavailable;
    if (!DeviceApi::decodeCommandId(command.id, record.id) ||
        !supportedDuration(command.durationSeconds) || !supportedTime(command.expiresAtUnixMs)) {
        return Decision::InvalidCommand;
    }
    const Decision time = verifyTime(now);
    if (time != Decision::Available) return time;
    if (command.expiresAtUnixMs <= now.unixMs) return Decision::Expired;

    bool hasCapacity = active_.count < commandCapacity;
    for (uint8_t i = 0; i < active_.count; ++i) {
        const Record& old = active_.records[i];
        if (std::memcmp(old.id, record.id, sizeof(record.id)) == 0) return Decision::Duplicate;
        if (old.expiresAtUnixMs <= now.unixMs) hasCapacity = true;
    }
    record.expiresAtUnixMs = command.expiresAtUnixMs;
    record.durationSeconds = command.durationSeconds;
    return hasCapacity ? Decision::Available : Decision::Full;
}

Decision Ledger::check(const DeviceApi::ManualCommand& command, TimeSample now) {
    Record record;
    return assess(command, now, record);
}

Decision Ledger::recordConsumed(const DeviceApi::ManualCommand& command, TimeSample now) {
    Record record;
    const Decision decision = assess(command, now, record);
    if (decision != Decision::Available) return decision;

    State next;
    next.verifiedThroughUnixMs = now.unixMs;
    for (uint8_t i = 0; i < active_.count; ++i) {
        const Record& old = active_.records[i];
        if (old.expiresAtUnixMs > now.unixMs) next.records[next.count++] = old;
    }
    next.records[next.count++] = record;
    return persist(next) ? Decision::Recorded : Decision::StorageFailure;
}
}
