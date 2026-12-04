#include "BoardConfig.h"
#include "irrigation/AutomaticIrrigation.h"
#include "irrigation/PumpController.h"
#include "network/DeviceApiResponse.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace {
using namespace DeviceApi;
using Status = ParseStatus;

#define CHECK(condition) do { \
    if (!(condition)) { \
        std::fprintf(stderr, "line %d: %s\n", __LINE__, #condition); \
        std::exit(1); \
    } \
} while (false)

const Clock noClock{false, 0};
const std::string config = R"({"startThresholdPercent":30,"stopThresholdPercent":60,)"
                           R"("runtimeLimitSeconds":480,"cooldownSeconds":1800,)"
                           R"("pulsesPerLitre":null,"soilDryRaw":null,"soilWetRaw":null})";
const std::string uuid = "6f1c1c1e-0a0e-4c1b-9d1d-0f6f7a2b3c4d";

std::string command(const std::string& id = uuid, const std::string& duration = "30",
                    const std::string& expires = "2024-02-29T00:00:45.123Z") {
    return R"({"id":")" + id + R"(","durationSeconds":)" + duration +
           R"(,"expiresAt":")" + expires + R"("})";
}

std::string response(const std::string& settings = config, const std::string& request = "null") {
    return R"({"status":"success","config":)" + settings + R"(,"command":)" + request + "}";
}

std::string replace(std::string input, const std::string& old, const std::string& value) {
    const size_t index = input.find(old);
    CHECK(index != std::string::npos);
    input.replace(index, old.size(), value);
    return input;
}

DeviceApiResponse parseValid(const std::string& json, Clock clock = noClock) {
    DeviceApiResponse parsed{};
    CHECK(parseResponse(json.data(), json.size(), clock, parsed) == Status::Valid);
    return parsed;
}

void rejects(const std::string& json, Status expected) {
    DeviceApiResponse previous = parseValid(response(config, command()));
    CHECK(parseResponse(json.data(), json.size(), noClock, previous) == expected);
    CHECK(previous.config.startThresholdPercent == 30 && previous.config.stopThresholdPercent == 60);
    CHECK(previous.config.runtimeLimitSeconds == 480 && previous.config.cooldownSeconds == 1800);
    CHECK(!previous.config.pulsesPerLitre.hasValue &&
          !previous.config.soilDryRaw.hasValue && !previous.config.soilWetRaw.hasValue);
    CHECK(previous.commandStatus == CommandStatus::UnverifiedTime);
    CHECK(previous.command.id == uuid && previous.command.durationSeconds == 30);
    CHECK(previous.command.expiresAtUnixMs == 1709164845123ULL);
}

void envelopeAndBounds() {
    const auto parsed = parseValid(response());
    CHECK(parsed.commandStatus == CommandStatus::None);
    CHECK(parsed.config.startThresholdPercent == 30 && parsed.config.stopThresholdPercent == 60);
    CHECK(parsed.config.runtimeLimitSeconds == 480 && parsed.config.cooldownSeconds == 1800);
    CHECK(!parsed.config.pulsesPerLitre.hasValue &&
          !parsed.config.soilDryRaw.hasValue && !parsed.config.soilWetRaw.hasValue);
    CHECK(parseValid(R"({"command":null,"st\u0061tus":"succ\u0065ss","config":)" + config + "}")
              .commandStatus == CommandStatus::None);

    rejects("[]", Status::InvalidEnvelope);
    rejects(R"({"error":"message"})", Status::UnexpectedField);
    rejects(replace(response(), "\"success\"", "\"error\""), Status::InvalidEnvelope);
    rejects(replace(response(), "\"success\"", "true"), Status::InvalidEnvelope);
    rejects(replace(response(), ",\"command\":null", ""), Status::MissingField);
    rejects(replace(response(), "\"status\":\"success\",", ""), Status::MissingField);
    rejects(replace(response(), "\"config\":" + config + ",", ""), Status::MissingField);
    rejects(replace(response(), R"("command":null)", R"("command":null,"command":null)"),
            Status::DuplicateField);
    rejects(replace(response(), R"("command":null)", R"("command":null,"comm\u0061nd":null)"),
            Status::DuplicateField);
    rejects(replace(response(), "\"command\"", "\"Command\""), Status::UnexpectedField);
    rejects(replace(response(), "\"command\"", "\"" + std::string(32, 'a') + "\""),
            Status::MalformedJson);
    rejects(replace(response(), "\"success\"", R"("success\u0000")"), Status::InvalidEnvelope);
    rejects(response() + "{}", Status::MalformedJson);
    rejects(response() + std::string(1, '\0'), Status::MalformedJson);
    rejects(response().substr(0, response().size() - 1), Status::MalformedJson);
    rejects(R"({"status":)", Status::InvalidEnvelope);
    rejects("", Status::MalformedJson);
    rejects(replace(response(), "null}", "null,}"), Status::MalformedJson);
    rejects(response("[[[[[null]]]]]"), Status::InvalidConfiguration);
    rejects(response(config, "[[[[[null]]]]]"), Status::InvalidCommand);
    std::string full = response();
    full.resize(maxResponseBodyBytes, ' ');
    parseValid(full);
    rejects(full + " ", Status::Oversized);
}

void configurationValidation() {
    const auto dry = replace(config, "\"soilDryRaw\":null", "\"soilDryRaw\":3300");
    const auto wet = replace(dry, "\"soilWetRaw\":null", "\"soilWetRaw\":1000");
    const auto measured = replace(wet, "\"pulsesPerLitre\":null", "\"pulsesPerLitre\":4.505e2");
    const auto partial = parseValid(response(dry)).config;
    CHECK(partial.soilDryRaw.hasValue && partial.soilDryRaw.value == 3300 &&
          !partial.soilWetRaw.hasValue);
    const auto complete = parseValid(response(measured)).config;
    CHECK(complete.soilWetRaw.hasValue && complete.soilWetRaw.value == 1000 &&
          complete.soilDryRaw.hasValue && complete.soilDryRaw.value == 3300);
    CHECK(complete.pulsesPerLitre.hasValue && complete.pulsesPerLitre.value == 450.5);

    rejects(response("null"), Status::InvalidConfiguration);
    rejects(response("{}"), Status::MissingField);
    rejects(response(replace(config, ",\"soilWetRaw\":null", "")), Status::MissingField);
    rejects(response(replace(config, ",\"pulsesPerLitre\":null", "")), Status::MissingField);
    rejects(response(replace(config, "\"soilDryRaw\":null", "\"soilDryRaw\":null,\"soilDryRaw\":null")),
            Status::DuplicateField);
    rejects(response(replace(config, "\"soilDryRaw\"", "\"soilRaw\"")), Status::UnexpectedField);
    for (const char* value : {"-1", "101", "60", "61", "30.0", "3e1", "030", "\"30\"", "null", "true"}) {
        rejects(response(replace(config, "\":30,", "\":" + std::string(value) + ",")),
                Status::InvalidConfiguration);
    }
    const auto limits = replace(replace(config, "\":30,", "\":0,"), "\":60,", "\":100,");
    CHECK(parseValid(response(limits)).config.stopThresholdPercent == 100);

    for (const char* value : {"0", "-1", "1.2", "2147484", "4294967296", "9999999999999999999"}) {
        rejects(response(replace(config, "480", value)), Status::InvalidConfiguration);
    }
    CHECK(parseValid(response(replace(config, "480", "2147483"))).config.runtimeLimitSeconds ==
          maxDurationSeconds);
    for (const char* value : {"-1", "2.5", "2147484", "4294967296", "false"}) {
        rejects(response(replace(config, "1800", value)), Status::InvalidConfiguration);
    }
    CHECK(parseValid(response(replace(config, "1800", "0"))).config.cooldownSeconds == 0);
    CHECK(parseValid(response(replace(config, "1800", "2147483"))).config.cooldownSeconds ==
          maxDurationSeconds);
    for (const char* value : {"-1", "4096", "1000.1", "4294967296", "\"3300\"", "{}", "true"}) {
        rejects(response(replace(wet, "3300", value)), Status::InvalidConfiguration);
    }
    rejects(response(replace(wet, "3300", "1000")), Status::InvalidConfiguration);
    rejects(response(replace(wet, "3300", "999")), Status::InvalidConfiguration);
    CHECK(parseValid(response(replace(replace(wet, "3300", "4095"), "1000", "0")))
              .config.soilWetRaw.hasValue);
    for (const char* value : {"0", "-1", "NaN", "Infinity", "1e999", "1e-999", "450.",
                              "4e", "4e+", "0450", "\"450\"", "true", "{}"}) {
        rejects(response(replace(config, "\"pulsesPerLitre\":null",
                                 "\"pulsesPerLitre\":" + std::string(value))),
                Status::InvalidConfiguration);
    }
}

void commandValidation() {
    constexpr uint64_t expiry = 1709164845123ULL;
    const auto json = response(config, command("6F1C1C1E-0A0E-4C1B-9D1D-0F6F7A2B3C4D"));
    const auto unverified = parseValid(json);
    CHECK(unverified.commandStatus == CommandStatus::UnverifiedTime);
    CHECK(unverified.command.id == uuid && unverified.command.durationSeconds == 30);
    CHECK(unverified.command.expiresAtUnixMs == expiry);
    CHECK(parseValid(json, {true, expiry - 1}).commandStatus == CommandStatus::Current);
    CHECK(parseValid(json, {true, expiry}).commandStatus == CommandStatus::Expired);
    CHECK(parseValid(json, {true, expiry + 1}).commandStatus == CommandStatus::Expired);
    CHECK(parseValid(json, {false, expiry + 1}).commandStatus == CommandStatus::UnverifiedTime);
    CHECK(parseValid(response(config, command(uuid, "480", "2024-02-29T00:00:45Z")))
              .command.expiresAtUnixMs == expiry - 123);
    CHECK(parseValid(response(config, command(uuid, "1", "2024-02-29T00:00:45.1Z")))
              .command.expiresAtUnixMs == expiry - 23);

    rejects(response(config, "false"), Status::InvalidCommand);
    rejects(response(config, "{}"), Status::MissingField);
    rejects(response(config, replace(command(), R"(,"durationSeconds":30)", "")), Status::MissingField);
    rejects(response(config, replace(command(), "\"id\"", "\"commandId\"")), Status::UnexpectedField);
    rejects(response(config, replace(command(), R"("durationSeconds":30)",
                                     R"("durationSeconds":30,"durationSeconds":30)")), Status::DuplicateField);
    for (const std::string& id : {std::string(), std::string("too-short"), uuid + "a",
                                  replace(uuid, "6f", "6z"), replace(uuid, "-", "_"),
                                  std::string("00000000-0000-0000-0000-000000000000")}) {
        rejects(response(config, command(id)), Status::InvalidCommand);
    }
    for (const char* value : {"0", "-1", "1.5", "481", "2147484", "4294967296", "\"30\"", "null"}) {
        rejects(response(config, command(uuid, value)), Status::InvalidCommand);
    }
    for (const char* value : {"", "2023-02-29T00:00:45Z", "2100-02-29T00:00:45Z",
                              "2024-02-30T00:00:45Z", "2024-00-29T00:00:45Z",
                              "2024-13-01T00:00:45Z", "2024-01-00T00:00:45Z",
                              "2024-02-29T24:00:45Z", "2024-02-29T00:60:45Z",
                              "2024-02-29T00:00:60Z", "2024-02-29T00:00:45",
                              "2024-02-29T00:00:45.Z", "2024-02-29T00:00:45.0000Z",
                              "2024-02-29T00:00:45+00:00", "2024-02-29t00:00:45z"}) {
        rejects(response(config, command(uuid, "30", value)), Status::InvalidCommand);
    }
}

void irrigationIsolation() {
    PumpController pump({BoardConfig::pumpSimulationRuntimeMs, BoardConfig::pumpSimulationCooldownMs,
                         BoardConfig::pumpSimulationPrimingMs, BoardConfig::soilFreshnessMs,
                         BoardConfig::flowFreshnessMs});
    AutomaticIrrigation automatic;
    const auto remoteSettings = replace(replace(config, "\":30,", "\":90,"), "\":60,", "\":95,");
    const auto remoteCommand = response(remoteSettings, command());
    const Clock beforeExpiry{true, 1709164845122ULL};
    CHECK(parseValid(remoteCommand, beforeExpiry).commandStatus == CommandStatus::Current);
    CHECK(pump.status().state == PumpController::State::Idle && !pump.status().armed);
    CHECK(automatic.inhibited());

    CHECK(pump.arm());
    automatic.arm();
    // 31% is above the local threshold and below the received threshold.
    for (uint32_t now : {250, 500, 750}) {
        automatic.recordSoil(31.0f, true, now, now, true);
        CHECK(!automatic.takeStartRequest(now));
    }

    constexpr uint32_t start = 1000;
    PumpController::Inputs inputs{true, start, true, start, 1000, 8};
    CHECK(pump.start(PumpController::Source::Manual, 12000, start, inputs) ==
          PumpController::StartResult::Started);
    rejects(response(remoteSettings, command(uuid, "481")), Status::InvalidCommand);
    CHECK(pump.status().state == PumpController::State::Running &&
          pump.status().source == PumpController::Source::Manual);
    CHECK(!automatic.takeStartRequest(start));
    inputs.soilValid = false;
    pump.update(start + 1, inputs);
    CHECK(pump.status().state == PumpController::State::Fault &&
          pump.status().reason == PumpController::Reason::SensorFault);
    parseValid(remoteCommand, beforeExpiry);
    CHECK(pump.status().state == PumpController::State::Fault && !pump.status().armed);
}
}

int main() {
    envelopeAndBounds();
    configurationValidation();
    commandValidation();
    irrigationIsolation();
    std::puts("PASS: typed device response, bounds, configuration, command expiry, and transactional output.");
}
