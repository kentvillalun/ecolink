#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <thread>

#include "commands/CommandMailbox.h"
#include "commands/ManualCommandEligibility.h"
#include "irrigation/IrrigationConfigManager.h"
#include "telemetry/PumpTelemetry.h"

namespace {
using namespace RemoteCommands;
using Clock = VerifiedCommandClock;
using State = PumpController::State;
using Source = PumpController::Source;
using ParseStatus = DeviceApi::ParseStatus;
constexpr uint64_t epochMs = 1767225600000ULL; // 2026-01-01T00:00:00.000Z
constexpr uint64_t uptimeMs = UINT32_MAX - 15;
constexpr PumpController::Limits limits{15000, 8000, 4000, 5000, 3000};
const char normalExpiry[] = "2026-01-01T00:00:45.000Z";

#define CHECK(condition) do { \
    if (!(condition)) { \
        std::fprintf(stderr, "line %d: %s\n", __LINE__, #condition); \
        std::exit(1); \
    } \
} while (false)

struct Flash final : Storage {
    bool usable = true, allowWrite = true;
    ReadStatus readStatus = ReadStatus::Missing;
    unsigned begins = 0, reads = 0, writes = 0;
    LedgerImage image;

    bool begin() override { ++begins; return usable; }
    ReadStatus read(LedgerImage& output) override {
        ++reads;
        if (readStatus == ReadStatus::Found) output = image;
        return readStatus;
    }
    bool write(const LedgerImage& next) override {
        ++writes;
        if (!allowWrite) return false;
        image = next;
        readStatus = ReadStatus::Found;
        return true;
    }
};

Clock::Reading timeAt(uint64_t elapsed) { return {epochMs + elapsed, uptimeMs + elapsed}; }

TimeSample ledgerTime(uint32_t elapsed) {
    const auto time = timeAt(elapsed);
    return {true, time.unixMs, static_cast<uint32_t>(time.uptimeMs)};
}

PumpController::Inputs inputsAt(Clock::Reading time) {
    const auto ms = static_cast<uint32_t>(time.uptimeMs);
    return {true, ms, true, ms, 1000, 0}; // Valid zero flow before startup.
}

std::string envelope(const std::string& command) {
    return R"({"status":"success","config":{"startThresholdPercent":30,"stopThresholdPercent":60,)"
           R"("runtimeLimitSeconds":480,"cooldownSeconds":1800,"pulsesPerLitre":null,)"
           R"("soilDryRaw":null,"soilWetRaw":null},"command":)" + command + "}";
}

std::string fixture(unsigned id, unsigned seconds, const char* expiry, bool uppercase = false) {
    char uuid[DeviceApi::commandIdLength + 1];
    const int length = std::snprintf(uuid, sizeof(uuid), "6%c1c1c1e-0a0e-4c1b-9d1d-%012x",
                                     uppercase ? 'F' : 'f', id);
    CHECK(length == static_cast<int>(DeviceApi::commandIdLength));
    return envelope(std::string(R"({"id":")") + uuid + R"(","durationSeconds":)" + std::to_string(seconds) +
                    R"(,"expiresAt":")" + expiry + "\"}");
}

DeviceApi::ParsedManualCommand parsed(const std::string& json) {
    DeviceApi::DeviceApiResponse response;
    DeviceApi::ParsedManualCommand output;
    CHECK(DeviceApi::parseResponse(json.data(), json.size(), {false, 0}, response, &output) == ParseStatus::Valid);
    CHECK(output.fromValidResponse());
    CHECK(response.commandStatus == (output.get() ? DeviceApi::CommandStatus::UnverifiedTime
                                                  : DeviceApi::CommandStatus::None));
    return output;
}

DeviceApi::ParsedManualCommand command(unsigned id, unsigned seconds = 6,
                                      const char* expiry = normalExpiry, bool uppercase = false) {
    auto result = parsed(fixture(id, seconds, expiry, uppercase));
    CHECK(result.get());
    return result;
}

struct TestContext {
    Flash flash;
    Ledger ledger{flash};
    Clock clock;
    PumpController controller{limits};
    ManualCommandEligibility manager{ledger, clock};

    void provisionFixture() {
        CHECK(ledger.begin() == Health::Unprovisioned);
        CHECK(ledger.provisionNewDevice() == Health::Ready);
    }

    Eligibility evaluate(const DeviceApi::ParsedManualCommand& candidate, uint32_t elapsed) {
        return evaluate(candidate, timeAt(elapsed), inputsAt(timeAt(elapsed)));
    }

    Eligibility evaluate(const DeviceApi::ParsedManualCommand& candidate, Clock::Reading now,
                         PumpController::Inputs inputs) {
        const unsigned begins = flash.begins, reads = flash.reads, writes = flash.writes;
        const auto before = controller.status();
        const auto result = manager.evaluate(candidate, now, controller, inputs);
        const auto after = controller.status();
        CHECK(flash.begins == begins && flash.reads == reads && flash.writes == writes);
        CHECK(before.state == after.state && before.source == after.source &&
              before.armed == after.armed && before.reason == after.reason);
        return result;
    }
};

void parsedCandidatesAndTrustedTime() {
    TestContext ctx;
    auto candidate = command(1);
    CHECK(candidate.get()->expiresAtUnixMs == epochMs + 45000 && candidate.get()->durationSeconds == 6);
    ctx.provisionFixture();
    CHECK(ctx.evaluate({}, 5) == Eligibility::InvalidCommand);
    CHECK(ctx.evaluate(parsed(envelope("null")), 5) == Eligibility::InvalidCommand);
    CHECK(ctx.controller.arm());
    CHECK(ctx.evaluate(candidate, 10) == Eligibility::UnverifiedUtc);
    CHECK(ctx.clock.confirmTrustedSync({0, uptimeMs}) == Clock::Status::Unverified);
    CHECK(ctx.evaluate(candidate, 10) == Eligibility::UnverifiedUtc);
    CHECK(ctx.clock.confirmTrustedSync(timeAt(10)) == Clock::Status::Verified);
    CHECK(ctx.evaluate(candidate, 16) == Eligibility::Eligible); // Full-width uptime crosses millis rollover.
    CHECK(ctx.evaluate(candidate, 44999) == Eligibility::Eligible);
    CHECK(ctx.evaluate(candidate, 45000) == Eligibility::Expired);
    CHECK(ctx.evaluate(candidate, 45001) == Eligibility::Expired);

    DeviceApi::DeviceApiResponse ignored;
    const auto invalid = fixture(1, 481, normalExpiry);
    CHECK(DeviceApi::parseResponse(invalid.data(), invalid.size(), {false, 0}, ignored, &candidate)
          == ParseStatus::InvalidCommand);
    CHECK(!candidate.fromValidResponse() && !candidate.get());
    CHECK(ctx.evaluate(candidate, 45002) == Eligibility::InvalidCommand);
    const auto longLived = command(2, 6, "2026-01-01T00:07:00.000Z");
    const uint32_t expires = 10 + Clock::maxConfirmationAgeMs;
    CHECK(ctx.evaluate(longLived, expires - 1) == Eligibility::Eligible);
    CHECK(ctx.evaluate(longLived, expires) == Eligibility::UnverifiedUtc);
    CHECK(ctx.clock.confirmTrustedSync(timeAt(expires + 1)) == Clock::Status::Verified);
    CHECK(ctx.evaluate(longLived, expires + 1) == Eligibility::Eligible);
    CHECK(ctx.flash.writes == 1 && pumpTelemetryState(ctx.controller.status()) == PumpTelemetryState::Idle);
}

void clockDiscontinuities() {
    const auto candidate = command(1);
    for (unsigned scenario = 0; scenario < 3; ++scenario) {
        TestContext ctx;
        ctx.provisionFixture();
        CHECK(ctx.clock.confirmTrustedSync(timeAt(0)) == Clock::Status::Verified);
        CHECK(ctx.controller.arm());
        CHECK(ctx.evaluate(candidate, 100) == Eligibility::Eligible);
        auto now = timeAt(101);
        if (scenario == 0) now.unixMs -= 2; // UTC moved backwards.
        if (scenario == 1) now.unixMs += clockToleranceMs + 1; // Forward wall-clock step.
        if (scenario == 2) now.uptimeMs -= 2; // Uptime moved backwards.
        CHECK(ctx.evaluate(candidate, now, inputsAt(now)) == Eligibility::ClockDiscontinuity);
        CHECK(ctx.clock.confirmTrustedSync(timeAt(102)) == Clock::Status::Discontinuity);
        CHECK(ctx.evaluate(candidate, 103) == Eligibility::ClockDiscontinuity);
    }
    TestContext prior;
    prior.provisionFixture();
    CHECK(prior.ledger.recordConsumed(*candidate.get(), ledgerTime(1000)) == Decision::Recorded);
    Ledger rebooted(prior.flash);
    CHECK(rebooted.begin() == Health::Ready);
    Clock clock;
    CHECK(clock.confirmTrustedSync(timeAt(999)) == Clock::Status::Verified);
    ManualCommandEligibility manager(rebooted, clock);
    CHECK(manager.evaluate(command(2), timeAt(999), prior.controller, inputsAt(timeAt(999))) ==
          Eligibility::ClockDiscontinuity);
}

void storageAndDuplicates() {
    const auto first = command(1);
    TestContext seed;
    seed.provisionFixture();
    CHECK(seed.ledger.recordConsumed(*first.get(), ledgerTime(10)) == Decision::Recorded);
    const auto uppercase = command(1, 6, normalExpiry, true);
    CHECK(seed.clock.confirmTrustedSync(timeAt(11)) == Clock::Status::Verified);
    CHECK(seed.evaluate(uppercase, 11) == Eligibility::PreviouslyConsumed);
    Ledger rebooted(seed.flash);
    CHECK(rebooted.begin() == Health::Ready);
    ManualCommandEligibility onReboot(rebooted, seed.clock);
    CHECK(onReboot.evaluate(uppercase, timeAt(12), seed.controller, inputsAt(timeAt(12))) ==
          Eligibility::PreviouslyConsumed);
    CHECK(seed.flash.writes == 2);

    for (unsigned state = 0; state < 7; ++state) {
        TestContext ctx;
        const Eligibility expected[] = {
            Eligibility::LedgerNotReady, Eligibility::LedgerNotReady, Eligibility::LedgerStorageFailure,
            Eligibility::LedgerStorageFailure, Eligibility::LedgerCorrupt, Eligibility::LedgerVersionUnsupported,
            Eligibility::LedgerStorageFailure
        };
        if (state == 2) ctx.flash.usable = false;
        if (state == 3) ctx.flash.readStatus = ReadStatus::Failed;
        if (state == 4 || state == 5) {
            ctx.flash = seed.flash;
            ctx.flash.image.bytes[state == 4 ? headerBytes + 1 : 4] ^= 1;
        }
        if (state == 6) {
            ctx.provisionFixture();
            ctx.flash.allowWrite = false;
            CHECK(ctx.ledger.recordConsumed(*first.get(), ledgerTime(5)) == Decision::StorageFailure);
        } else if (state != 0) {
            ctx.ledger.begin();
        }
        CHECK(ctx.clock.confirmTrustedSync(timeAt(10)) == Clock::Status::Verified);
        CHECK(ctx.evaluate(first, 10) == expected[state]);
    }

    TestContext full;
    full.provisionFixture();
    for (unsigned i = 1; i <= commandCapacity; ++i) {
        CHECK(full.ledger.recordConsumed(*command(i).get(), ledgerTime(10)) == Decision::Recorded);
    }
    CHECK(full.clock.confirmTrustedSync(timeAt(10)) == Clock::Status::Verified);
    CHECK(full.controller.arm());
    auto next = command(commandCapacity + 1, 6, "2026-01-01T00:01:00.000Z");
    const auto bytes = full.flash.image;
    CHECK(full.evaluate(next, 44999) == Eligibility::LedgerFull);
    CHECK(full.evaluate(next, 45000) == Eligibility::Eligible);
    CHECK(full.flash.writes == 1 + commandCapacity);
    CHECK(std::memcmp(full.flash.image.bytes, bytes.bytes, ledgerBytes) == 0);
}

void controllerAndConfiguration() {
    TestContext ctx;
    ctx.provisionFixture();
    CHECK(ctx.clock.confirmTrustedSync(timeAt(0)) == Clock::Status::Verified);
    const auto candidate = command(1, 10);
    CHECK(ctx.evaluate(candidate, 20) == Eligibility::ControllerDisarmed);
    CHECK(ctx.controller.arm());
    CHECK(ctx.evaluate(candidate, 20) == Eligibility::Eligible);
    CHECK(ctx.evaluate(command(2, 16), 20) == Eligibility::DurationExceedsLimit);
    CHECK(ctx.evaluate(command(2, 480), 20) == Eligibility::DurationExceedsLimit);
    CHECK(ctx.evaluate(command(2, 15), 20) == Eligibility::Eligible);

    IrrigationConfigManager config;
    DeviceApi::Configuration adjusted;
    adjusted.startThresholdPercent = 30;
    adjusted.stopThresholdPercent = 60;
    adjusted.runtimeLimitSeconds = 8;
    adjusted.cooldownSeconds = 8;
    CHECK(config.stage(adjusted) == IrrigationConfigManager::StageResult::Staged);
    CHECK(ctx.evaluate(candidate, 20) == Eligibility::Eligible);
    CHECK(config.applyPending(ctx.controller));
    CHECK(ctx.evaluate(candidate, 21) == Eligibility::DurationExceedsLimit);
    CHECK(ctx.evaluate(command(2, 8), 21) == Eligibility::Eligible);

    const auto now = timeAt(22);
    auto inputs = inputsAt(now);
    auto bad = inputs;
    bad.soilValid = false;
    CHECK(ctx.evaluate(command(2), now, bad) == Eligibility::SensorUnavailable);
    bad = inputs;
    bad.soilAt -= limits.soilFreshMs;
    CHECK(ctx.evaluate(command(2), now, bad) == Eligibility::SensorUnavailable);
    bad = inputs;
    bad.flowValid = false;
    CHECK(ctx.evaluate(command(2), now, bad) == Eligibility::SensorUnavailable);
    bad = inputs;
    bad.flowAt -= limits.flowFreshMs;
    CHECK(ctx.evaluate(command(2), now, bad) == Eligibility::SensorUnavailable);
    bad = inputs;
    bad.flowWindowMs = 0;
    CHECK(ctx.evaluate(command(2), now, bad) == Eligibility::SensorUnavailable);
    CHECK(ctx.evaluate(command(2), now, inputs) == Eligibility::Eligible);
    CHECK(ctx.controller.status().state == State::Idle);

    const auto millis = static_cast<uint32_t>(now.uptimeMs);
    CHECK(ctx.controller.start(Source::Auto, 0, millis, inputs) == PumpController::StartResult::Started);
    CHECK(ctx.evaluate(command(2), 23) == Eligibility::ControllerBusy);
    CHECK(ctx.controller.status().source == Source::Auto);
    ctx.controller.stop(millis + 1);
    CHECK(ctx.controller.status().state == State::Cooldown);
    CHECK(ctx.evaluate(command(2), 24) == Eligibility::Eligible);
    CHECK(ctx.controller.start(Source::Manual, 6000, millis + 2, inputs) == PumpController::StartResult::Started);
    CHECK(ctx.evaluate(command(2), 25) == Eligibility::ControllerBusy);
    CHECK(ctx.controller.status().source == Source::Manual);
    bad = inputs;
    bad.soilValid = false;
    ctx.controller.update(millis + 3, bad);
    CHECK(ctx.evaluate(command(2), 26) == Eligibility::ControllerFaultLatched);
    CHECK(ctx.controller.status().state == State::Fault && !ctx.controller.status().armed);
    CHECK(ctx.controller.status().reason == PumpController::Reason::SensorFault);
}

void boundedHandoff() {
    using Offer = CommandMailbox::Offer;
    using Take = CommandMailbox::Take;
    CommandMailbox mailbox;
    const auto first = command(1);
    const auto second = command(2);
    const auto empty = parsed(envelope("null"));
    DeviceApi::ParsedManualCommand out;
    CHECK(mailbox.take(out) == Take::Empty && !out.get());
    CHECK(mailbox.offer(first) == Offer::Accepted && mailbox.offer(first) == Offer::Duplicate);
    CHECK(mailbox.offer(command(1, 7)) == Offer::Conflict);
    CHECK(mailbox.offer(command(1, 6, "2026-01-01T00:00:46.000Z")) == Offer::Conflict);
    CHECK(mailbox.offer({}) == Offer::Invalid);
    CHECK(mailbox.take(out) == Take::Candidate && out.get()->durationSeconds == 6 &&
          out.get()->expiresAtUnixMs == epochMs + 45000);
    CHECK(mailbox.offer(first) == Offer::Accepted && mailbox.offer(second) == Offer::Replaced);
    CHECK(mailbox.take(out) == Take::Candidate && std::strcmp(out.get()->id, second.get()->id) == 0);
    CHECK(mailbox.offer(first) == Offer::Accepted && mailbox.offer(empty) == Offer::Cleared);
    CHECK(mailbox.offer(empty) == Offer::Empty && mailbox.take(out) == Take::Empty && !out.get());

    TestContext ctx;
    ctx.provisionFixture();
    CHECK(ctx.clock.confirmTrustedSync(timeAt(0)) == Clock::Status::Verified && ctx.controller.arm());
    CHECK(mailbox.offer(first) == Offer::Accepted);
    CHECK(mailbox.take(out) == Take::Candidate && ctx.evaluate(out, 45000) == Eligibility::Expired);

    constexpr unsigned last = 2000;
    std::atomic<bool> done{false};
    std::thread producer([&] {
        for (unsigned i = 1; i <= last; ++i) {
            const auto next = command(i, 1 + i % 12, "2026-01-01T00:01:00.000Z");
            Offer status;
            do {
                status = mailbox.offer(next);
                if (status == Offer::Busy) std::this_thread::yield();
            } while (status == Offer::Busy);
            CHECK(status == Offer::Accepted || status == Offer::Replaced);
        }
        done.store(true, std::memory_order_release);
    });
    unsigned latest = 0;
    const auto receive = [&] {
        if (mailbox.take(out) != Take::Candidate) return;
        const auto* value = out.get();
        CHECK(value);
        const auto id = static_cast<unsigned>(std::strtoul(value->id + 24, nullptr, 16));
        CHECK(id > latest && value->durationSeconds == 1 + id % 12);
        CHECK(value->expiresAtUnixMs == epochMs + 60000);
        CHECK(ctx.evaluate(out, 45001) == Eligibility::Eligible);
        latest = id;
    };
    while (!done.load(std::memory_order_acquire)) receive();
    producer.join();
    receive();
    CHECK(latest == last && ctx.flash.writes == 1 && ctx.controller.status().state == State::Idle);
}
}

int main() {
    parsedCandidatesAndTrustedTime();
    clockDiscontinuities();
    storageAndDuplicates();
    controllerAndConfiguration();
    boundedHandoff();
    std::puts("PASS: parsed command provenance, verified time, durable duplicate checks, manual policy and concurrent handoff.");
}
