#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include "commands/RemoteCommandLedger.h"
#include "irrigation/PumpController.h"

namespace {
using namespace RemoteCommands;
constexpr uint64_t baseTime = 1770000000000ULL;
constexpr uint32_t bootMillis = UINT32_MAX - 200;

#define CHECK(condition) do { \
    if (!(condition)) { \
        std::fprintf(stderr, "line %d: %s\n", __LINE__, #condition); \
        std::exit(1); \
    } \
} while (false)

struct MemoryStorage final : Storage {
    enum class WriteMode { Replace, Reject, Torn, CommittedButReportedFailure, FalseSuccess };
    LedgerImage image;
    unsigned begins = 0, reads = 0, writes = 0;
    ReadStatus status = ReadStatus::Missing;
    WriteMode mode = WriteMode::Replace;
    bool ready = true;

    bool begin() override {
        ++begins;
        return ready;
    }
    ReadStatus read(LedgerImage& out) override {
        ++reads;
        if (status == ReadStatus::Found) out = image;
        return status;
    }
    bool write(const LedgerImage& next) override {
        ++writes;
        switch (mode) {
            case WriteMode::Replace: image = next; status = ReadStatus::Found; return true;
            case WriteMode::Torn:
                std::memcpy(image.bytes, next.bytes, headerBytes + recordBytes / 2);
                status = ReadStatus::Found;
                return false;
            case WriteMode::CommittedButReportedFailure:
                image = next; status = ReadStatus::Found; return false;
            case WriteMode::FalseSuccess: return true;
            case WriteMode::Reject: return false;
        }
        return false;
    }
};

TimeSample timeAt(uint32_t afterBoot, bool verified = true) {
    return {verified, baseTime + afterBoot, bootMillis + afterBoot};
}

DeviceApi::ManualCommand command(unsigned id, uint32_t expiresAfter = 45000) {
    DeviceApi::ManualCommand result;
    const int length = std::snprintf(result.id, sizeof(result.id), "6f1c1c1e-0a0e-4c1b-9d1d-%012x", id);
    CHECK(length == static_cast<int>(DeviceApi::commandIdLength));
    result.durationSeconds = 30;
    result.expiresAtUnixMs = baseTime + expiresAfter;
    return result;
}

void provision(Ledger& ledger, MemoryStorage& storage) {
    CHECK(ledger.health() == Health::Unopened);
    CHECK(ledger.check(command(1), timeAt(10)) == Decision::Unavailable);
    CHECK(ledger.begin() == Health::Unprovisioned);
    CHECK(ledger.begin() == Health::Unprovisioned && storage.begins == 1 && storage.writes == 0);
    CHECK(ledger.recordConsumed(command(1), timeAt(10)) == Decision::Unavailable);
    CHECK(ledger.provisionNewDevice() == Health::Ready && storage.writes == 1);
    CHECK(ledger.provisionNewDevice() == Health::Ready && storage.writes == 1);
}

void checksAndReboot() {
    MemoryStorage flash;
    Ledger ledger(flash);
    const auto first = command(1);
    provision(ledger, flash);
    CHECK(ledger.check(first, timeAt(10, false)) == Decision::UnverifiedTime);
    CHECK(ledger.recordConsumed(first, timeAt(10, false)) == Decision::UnverifiedTime);
    CHECK(ledger.check(first, timeAt(10)) == Decision::Available && flash.writes == 1);
    CHECK(ledger.recordConsumed(first, timeAt(10)) == Decision::Recorded && flash.writes == 2);
    CHECK(flash.image.bytes[headerBytes] == 0x6f && flash.image.bytes[headerBytes + 15] == 1);
    CHECK(ledger.recordConsumed(first, timeAt(20)) == Decision::Duplicate);
    auto uppercase = first;
    uppercase.id[1] = 'F';
    CHECK(ledger.recordConsumed(uppercase, timeAt(20)) == Decision::Duplicate && flash.writes == 2);
    uppercase.expiresAtUnixMs += 1000;
    CHECK(ledger.recordConsumed(uppercase, timeAt(20)) == Decision::Duplicate && flash.writes == 2);
    CHECK(ledger.recordConsumed(command(2), timeAt(250)) == Decision::Recorded); // millis wraps
    CHECK(ledger.check(command(3, 250), timeAt(250)) == Decision::Expired);
    CHECK(ledger.recordConsumed(command(3, 249), timeAt(250)) == Decision::Expired);
    CHECK(ledger.recordConsumed(command(3, 251), timeAt(250, false)) == Decision::UnverifiedTime);
    CHECK(flash.writes == 3);

    Ledger rebooted(flash);
    CHECK(rebooted.begin() == Health::Ready);
    CHECK(rebooted.recordConsumed(first, timeAt(300, false)) == Decision::UnverifiedTime);
    CHECK(rebooted.recordConsumed(first, timeAt(300)) == Decision::Duplicate);
    CHECK(rebooted.recordConsumed(command(2), timeAt(300)) == Decision::Duplicate && flash.writes == 3);
    CHECK(rebooted.recordConsumed(command(3), timeAt(310)) == Decision::Recorded);

    auto invalid = command(4);
    invalid.id[36] = 'x';
    CHECK(rebooted.check(invalid, timeAt(310)) == Decision::InvalidCommand);
    invalid = command(4);
    invalid.id[8] = '_';
    CHECK(rebooted.check(invalid, timeAt(310)) == Decision::InvalidCommand);
    invalid = command(4);
    invalid.durationSeconds = 0;
    CHECK(rebooted.check(invalid, timeAt(310)) == Decision::InvalidCommand);
    invalid.durationSeconds = UINT32_MAX;
    CHECK(rebooted.check(invalid, timeAt(310)) == Decision::InvalidCommand && flash.writes == 4);
}

void storageFailures() {
    MemoryStorage missing;
    missing.ready = false;
    Ledger failedInit(missing);
    CHECK(failedInit.begin() == Health::StorageFailure && missing.reads == 0);
    CHECK(failedInit.provisionNewDevice() == Health::StorageFailure && missing.writes == 0);

    MemoryStorage unreadable;
    unreadable.status = ReadStatus::Failed;
    Ledger failedRead(unreadable);
    CHECK(failedRead.begin() == Health::StorageFailure && unreadable.writes == 0);
    CHECK(failedRead.recordConsumed(command(1), timeAt(0)) == Decision::Unavailable);

    MemoryStorage seeded;
    Ledger seedLedger(seeded);
    provision(seedLedger, seeded);
    CHECK(seedLedger.recordConsumed(command(1), timeAt(10)) == Decision::Recorded);
    for (const auto mode : {MemoryStorage::WriteMode::Reject, MemoryStorage::WriteMode::Torn,
                            MemoryStorage::WriteMode::CommittedButReportedFailure,
                            MemoryStorage::WriteMode::FalseSuccess}) {
        auto flash = seeded;
        Ledger firstBoot(flash);
        CHECK(firstBoot.begin() == Health::Ready);
        flash.mode = mode;
        CHECK(firstBoot.recordConsumed(command(2), timeAt(20)) == Decision::StorageFailure);
        CHECK(firstBoot.recordConsumed(command(3), timeAt(30)) == Decision::Unavailable);
        CHECK(firstBoot.provisionNewDevice() == Health::StorageFailure);
        CHECK(flash.writes == 3);

        Ledger rebooted(flash);
        if (mode == MemoryStorage::WriteMode::Torn) {
            CHECK(rebooted.begin() == Health::Corrupt);
            CHECK(rebooted.provisionNewDevice() == Health::Corrupt && flash.writes == 3);
        } else {
            CHECK(rebooted.begin() == Health::Ready);
            CHECK(rebooted.check(command(1), timeAt(30)) == Decision::Duplicate);
            const auto state = mode == MemoryStorage::WriteMode::CommittedButReportedFailure ?
                               Decision::Duplicate : Decision::Available;
            CHECK(rebooted.check(command(2), timeAt(30)) == state);
        }
    }

    auto shortImage = seeded;
    shortImage.status = ReadStatus::InvalidSize;
    Ledger incomplete(shortImage);
    CHECK(incomplete.begin() == Health::Corrupt);
    shortImage.status = ReadStatus::Found;
    shortImage.image.bytes[headerBytes + 1] ^= 1;
    Ledger corrupted(shortImage);
    CHECK(corrupted.begin() == Health::Corrupt && corrupted.provisionNewDevice() == Health::Corrupt);
    auto newer = seeded;
    ++newer.image.bytes[4];
    Ledger incompatible(newer);
    CHECK(incompatible.begin() == Health::UnsupportedVersion);
    CHECK(incompatible.provisionNewDevice() == Health::UnsupportedVersion && newer.writes == 2);

    auto lost = seeded;
    lost.status = ReadStatus::Missing;
    Ledger noAutomaticReprovision(lost);
    CHECK(noAutomaticReprovision.begin() == Health::Unprovisioned);
    CHECK(noAutomaticReprovision.recordConsumed(command(1), timeAt(100)) == Decision::Unavailable);
    CHECK(lost.writes == 2);

    MemoryStorage noOverwrite;
    Ledger newDevice(noOverwrite);
    CHECK(newDevice.begin() == Health::Unprovisioned);
    noOverwrite.image = seeded.image;
    noOverwrite.status = ReadStatus::Found;
    CHECK(newDevice.provisionNewDevice() == Health::StorageFailure && noOverwrite.writes == 0);
}

void capacityTimeAndCleanup() {
    MemoryStorage flash;
    Ledger ledger(flash);
    provision(ledger, flash);
    for (unsigned id = 1; id <= commandCapacity; ++id) {
        CHECK(ledger.recordConsumed(command(id, id == 1 ? 1000 : 45000), timeAt(100)) == Decision::Recorded);
    }
    const unsigned writes = flash.writes;
    const auto fresh = command(commandCapacity + 1);
    CHECK(ledger.check(fresh, timeAt(999)) == Decision::Full);
    CHECK(ledger.recordConsumed(fresh, timeAt(999)) == Decision::Full && flash.writes == writes);
    CHECK(ledger.recordConsumed(fresh, timeAt(1000, false)) == Decision::UnverifiedTime);
    CHECK(ledger.check(command(1, 1000), timeAt(1000)) == Decision::Expired && flash.writes == writes);
    CHECK(ledger.recordConsumed(fresh, timeAt(1000)) == Decision::Recorded && flash.writes == writes + 1);
    CHECK(ledger.check(command(2), timeAt(1000)) == Decision::Duplicate);
    CHECK(ledger.check(command(commandCapacity + 2), timeAt(1000)) == Decision::Full);

    Ledger rolledBack(flash);
    CHECK(rolledBack.begin() == Health::Ready);
    CHECK(rolledBack.recordConsumed(command(1, 1000), timeAt(998)) == Decision::ClockDiscontinuity);
    CHECK(rolledBack.recordConsumed(fresh, timeAt(1000)) == Decision::ClockDiscontinuity);
    CHECK(flash.writes == writes + 1);
    Ledger correctTime(flash);
    CHECK(correctTime.begin() == Health::Ready);
    CHECK(correctTime.check(command(1, 1000), timeAt(1001)) == Decision::Expired);
    CHECK(correctTime.check(fresh, timeAt(1001)) == Decision::Duplicate);
    CHECK(correctTime.check(fresh, timeAt(1000)) == Decision::ClockDiscontinuity);

    Ledger discontinuity(flash);
    CHECK(discontinuity.begin() == Health::Ready);
    CHECK(discontinuity.check(fresh, timeAt(1000)) == Decision::Duplicate);
    TimeSample leap = timeAt(20000);
    leap.monotonicMs = bootMillis + 1001;
    CHECK(discontinuity.recordConsumed(command(1), leap) == Decision::ClockDiscontinuity);
    CHECK(flash.writes == writes + 1);

    Ledger monotonicReset(flash);
    CHECK(monotonicReset.begin() == Health::Ready);
    CHECK(monotonicReset.check(fresh, timeAt(1001)) == Decision::Duplicate);
    auto brokenMono = timeAt(1002);
    brokenMono.monotonicMs = bootMillis + 1000;
    CHECK(monotonicReset.check(fresh, brokenMono) == Decision::ClockDiscontinuity);
}

void pumpIsolation() {
    MemoryStorage flash;
    Ledger ledger(flash);
    provision(ledger, flash);
    PumpController pump({15000, 8000, 4000, 5000, 3000});
    CHECK(ledger.recordConsumed(command(1), timeAt(100)) == Decision::Recorded);
    CHECK(pump.status().state == PumpController::State::Idle && !pump.status().armed);
    CHECK(pump.arm());
    CHECK(pump.start(PumpController::Source::Manual, 6000, 100, {true, 100, true, 100, 1000, 75}) ==
          PumpController::StartResult::Started);
    flash.mode = MemoryStorage::WriteMode::Reject;
    CHECK(ledger.recordConsumed(command(2), timeAt(101)) == Decision::StorageFailure);
    pump.update(101, {false, 101, true, 101, 1000, 75});
    CHECK(pump.status().state == PumpController::State::Fault &&
          pump.status().reason == PumpController::Reason::SensorFault && !pump.status().armed);
    Ledger rebooted(flash);
    CHECK(rebooted.begin() == Health::Ready && rebooted.check(command(1), timeAt(200)) == Decision::Duplicate);
    CHECK(pump.status().state == PumpController::State::Fault && !pump.status().armed);
}
}

int main() {
    checksAndReboot();
    storageFailures();
    capacityTimeAndCleanup();
    pumpIsolation();
    std::puts("PASS: durable deduplication, capacity and expiry, reboot and clock faults, torn writes, and pump isolation.");
}
