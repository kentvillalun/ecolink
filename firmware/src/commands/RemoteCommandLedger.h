#pragma once

#include <stddef.h>
#include <stdint.h>

#include "network/DeviceApiResponse.h"

namespace RemoteCommands {
constexpr size_t commandCapacity = 16;
constexpr size_t recordBytes = DeviceApi::commandIdBytes + sizeof(uint64_t) + sizeof(uint32_t);
constexpr size_t headerBytes = 16;
constexpr size_t ledgerBytes = headerBytes + commandCapacity * recordBytes + sizeof(uint32_t);
constexpr uint64_t earliestVerifiedUtcMs = 1704067200000ULL; // 2024-01-01
constexpr uint64_t latestVerifiedUtcMs = 253402300799999ULL; // End of parser year 9999
constexpr uint64_t clockToleranceMs = 2000;

struct LedgerImage {
    uint8_t bytes[ledgerBytes]{};
};

enum class ReadStatus { Found, Missing, InvalidSize, Failed };

class Storage {
public:
    virtual ~Storage() = default;
    virtual bool begin() = 0;
    virtual ReadStatus read(LedgerImage& image) = 0;
    // Success means the entire replacement has been durably committed.
    virtual bool write(const LedgerImage& image) = 0;
};

struct TimeSample {
    // The caller must establish UTC trust independently of HTTP/TLS time plausibility.
    bool verified;
    uint64_t unixMs;
    uint32_t monotonicMs;
};

enum class Health { Unopened, Ready, Unprovisioned, StorageFailure, Corrupt, UnsupportedVersion };
enum class Decision {
    Available, Recorded, Unavailable, InvalidCommand, UnverifiedTime, ClockDiscontinuity,
    Expired, Duplicate, Full, StorageFailure
};

// A single storage worker owns this object and the Storage backend.
class Ledger {
public:
    explicit Ledger(Storage& storage) : storage_(storage) {}
    Ledger(const Ledger&) = delete;
    Ledger& operator=(const Ledger&) = delete;

    Health begin();
    Health health() const { return health_; }
    // Explicit first-use provisioning for a device known to have no command history.
    // Never call this in response to a missing record during normal operation.
    Health provisionNewDevice();
    Decision check(const DeviceApi::ManualCommand& command, TimeSample now);
    Decision recordConsumed(const DeviceApi::ManualCommand& command, TimeSample now);

private:
    struct Record {
        uint8_t id[DeviceApi::commandIdBytes]{};
        uint64_t expiresAtUnixMs = 0;
        uint32_t durationSeconds = 0;
    };

    struct State {
        Record records[commandCapacity]{};
        uint64_t verifiedThroughUnixMs = 0;
        uint8_t count = 0;
    };

    static LedgerImage encode(const State& state);
    static Health decode(const LedgerImage& image, State& state);
    bool persist(const State& next);
    Decision assess(const DeviceApi::ManualCommand& command, TimeSample now, Record& record);
    Decision verifyTime(TimeSample now);

    Storage& storage_;
    State active_{};
    Health health_ = Health::Unopened;
    TimeSample previousTime_{false, 0, 0};
    bool clockFault_ = false;
};
}
