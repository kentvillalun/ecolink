#include "TelemetryPublisher.h"

#include <Arduino.h>
#include <WiFi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>
#include <type_traits>
#include <ctime>

#include "DeviceConfigurationMailbox.h"
#include "PumpSimulationBuild.h"
#include "TelemetryHttp.h"
#include "telemetry/SensorSnapshot.h"
#include "telemetry/TelemetryPreview.h"
#ifdef ECOLINK_FLOW_EVENTS
#include <esp_system.h>
#include <cstdio>
#include "telemetry/WateringDetector.h"
#endif

#ifdef ECOLINK_ENABLE_TELEMETRY
#include "TelemetryCredentials.local.h"
#else
namespace TelemetryCredentials {
constexpr bool enabled = false;
constexpr char host[] = "";
constexpr uint16_t port = 0;
constexpr bool https = true;
constexpr bool allowPlainHttpForTest = false;
constexpr char deviceKey[] = "";
constexpr char trustedCaPem[] = "";
constexpr char ntpServer[] = "";
}
#endif

namespace {
constexpr TelemetryEndpoint endpoint{
    TelemetryCredentials::host, TelemetryCredentials::port, TelemetryCredentials::https,
    TelemetryCredentials::allowPlainHttpForTest, TelemetryCredentials::deviceKey,
    TelemetryCredentials::trustedCaPem
};
constexpr uint32_t maxQueueAgeMs = 1000;
constexpr uint32_t faultRetryMs = 20000;
constexpr uint32_t rejectedRetryMs = 60000;
constexpr uint32_t workerStackBytes = 12288;
constexpr time_t earliestValidUtc = 1704067200;

enum class Notice { Response, WaitingForClock, PayloadTooLarge };
struct Report {
    Notice notice;
    TelemetryOutcome outcome;
    unsigned status;
    uint32_t retryMs;
};

struct QueuedSnapshot {
    SensorSnapshot snapshot;
    uint32_t pumpRevision;
};

QueueHandle_t pending = nullptr;
QueueHandle_t reports = nullptr;
PumpTelemetryState lastSubmittedPump = PumpTelemetryState::Idle; // Owned by the submitting loop.
std::atomic<uint32_t> latestPumpRevision{0};
static_assert(std::is_trivially_copyable<QueuedSnapshot>::value, "Queue entries are copied by value");

class PayloadBuffer : public Print {
public:
    size_t write(uint8_t byte) override {
        if (length == sizeof(bytes)) {
            overflow = true;
            return 0;
        }
        bytes[length++] = static_cast<char>(byte);
        return 1;
    }

    char bytes[384]{};
    size_t length = 0;
    bool overflow = false;
};

#ifdef ECOLINK_FLOW_EVENTS
struct QueuedWatering {
    Watering watering;
    uint32_t id; // Stays the same on retries, so the server never stores it twice.
};
QueueHandle_t waterings = nullptr;

void formatUtc(char (&out)[24], time_t when) {
    struct tm utc{};
    gmtime_r(&when, &utc);
    strftime(out, sizeof(out), "%Y-%m-%dT%H:%M:%SZ", &utc);
}

// Sends the oldest waiting watering. It is removed once accepted or refused.
void sendPendingWatering() {
    QueuedWatering item{};
    const time_t now = time(nullptr);
    if (!waterings || now < earliestValidUtc || xQueuePeek(waterings, &item, 0) != pdTRUE) {
        return;
    }
    const uint32_t nowMs = millis();
    char startedAt[24];
    char endedAt[24];
    formatUtc(startedAt, now - static_cast<time_t>((nowMs - item.watering.startedAtMs) / 1000));
    formatUtc(endedAt, now - static_cast<time_t>((nowMs - item.watering.endedAtMs) / 1000));
    char body[320];
    // startSource and stopReason are MANUAL: the pump is switched by hand.
    const int length = snprintf(
        body, sizeof(body),
        "{\"eventId\":\"flow-%08lx\",\"startSource\":\"MANUAL\",\"stopReason\":\"MANUAL_STOP\","
        "\"startedAt\":\"%s\",\"endedAt\":\"%s\",\"durationSeconds\":%lu,\"litres\":%.3f,"
        "\"startThresholdPercent\":30,\"stopThresholdPercent\":60}",
        static_cast<unsigned long>(item.id), startedAt, endedAt,
        static_cast<unsigned long>((item.watering.endedAtMs - item.watering.startedAtMs) / 1000),
        item.watering.litres);
    if (length <= 0 || length >= static_cast<int>(sizeof(body))) {
        xQueueReceive(waterings, &item, 0);
        return;
    }
    const TelemetryResult result = postWateringEvent(endpoint, body, length);
    Serial.printf("Watering event HTTP %u.\r\n", result.status);
    if (result.outcome == TelemetryOutcome::Success || result.outcome == TelemetryOutcome::Rejected) {
        xQueueReceive(waterings, &item, 0);
    }
}
#endif

uint32_t retryDelay(const TelemetryResult& result) {
    switch (result.outcome) {
        case TelemetryOutcome::Success:
        case TelemetryOutcome::AuthenticationRejected:
        case TelemetryOutcome::Superseded:
            return 0;
        case TelemetryOutcome::RateLimited:
            return result.retryAfterMs;
        case TelemetryOutcome::Rejected:
            return rejectedRetryMs;
        default:
            return faultRetryMs;
    }
}

void transmit(void*) {
    uint32_t lastCompletedMs = millis();
    uint32_t retryMs = 0;
    bool authRejected = false;
    bool timeStarted = false;
    bool clockReported = false;
    QueuedSnapshot entry{};
    for (;;) {
        if (xQueueReceive(pending, &entry, portMAX_DELAY) != pdTRUE) {
            continue;
        }
        const auto& snapshot = entry.snapshot;
        const TelemetryDispatchGuard dispatch{&latestPumpRevision, entry.pumpRevision};
        const uint32_t now = millis();
        if (!dispatch.current() || authRejected || now - lastCompletedMs < retryMs ||
            now - snapshot.createdAtMs >= maxQueueAgeMs || WiFi.status() != WL_CONNECTED) {
            continue;
        }
        if (endpoint.https && !timeStarted) {
            configTime(0, 0, TelemetryCredentials::ntpServer);
            timeStarted = true;
        }
        if (endpoint.https && time(nullptr) < earliestValidUtc) {
            if (!clockReported) {
                const Report report{Notice::WaitingForClock, TelemetryOutcome::TlsError, 0, 0};
                xQueueOverwrite(reports, &report);
                clockReported = true;
            }
            continue;
        }
        PayloadBuffer payload;
        writeTelemetryJson(payload, snapshot);
        if (payload.overflow || payload.length == 0) {
            const Report report{Notice::PayloadTooLarge, TelemetryOutcome::Malformed, 0, 0};
            xQueueOverwrite(reports, &report);
            continue;
        }
        const TelemetryResult result = postTelemetry(endpoint, payload.bytes, payload.length, dispatch);
        if (result.outcome == TelemetryOutcome::Superseded) {
            continue;
        }
        if (result.hasConfiguration) {
            DeviceApi::configurationMailbox().offer(result.configuration);
        }
        lastCompletedMs = millis();
        retryMs = retryDelay(result);
        authRejected = result.outcome == TelemetryOutcome::AuthenticationRejected;
        const Report report{Notice::Response, result.outcome, result.status, retryMs};
        xQueueOverwrite(reports, &report);
#ifdef ECOLINK_FLOW_EVENTS
        if (result.outcome == TelemetryOutcome::Success) {
            sendPendingWatering();
        }
#endif
    }
}

const char* outcomeLabel(TelemetryOutcome outcome) {
    switch (outcome) {
        case TelemetryOutcome::Success: return "accepted";
        case TelemetryOutcome::NetworkError: return "network error or timeout";
        case TelemetryOutcome::TlsError: return "TLS connection or certificate validation failed";
        case TelemetryOutcome::Malformed: return "malformed response";
        case TelemetryOutcome::AuthenticationRejected: return "authentication rejected; paused until restart";
        case TelemetryOutcome::RateLimited: return "rate limited";
        case TelemetryOutcome::ServerError: return "server error";
        case TelemetryOutcome::Rejected: return "HTTP response rejected";
        case TelemetryOutcome::Superseded: return "superseded";
    }
    return "unknown result";
}
}

TelemetryPublisher::Startup TelemetryPublisher::begin() {
    if (!TelemetryCredentials::enabled) {
        return Startup::Disabled;
    }
    if (!validTelemetryEndpoint(endpoint) || (endpoint.https && TelemetryCredentials::ntpServer[0] == '\0')) {
        return Startup::InvalidConfig;
    }
    pending = xQueueCreate(1, sizeof(QueuedSnapshot));
    reports = xQueueCreate(1, sizeof(Report));
#ifdef ECOLINK_FLOW_EVENTS
    waterings = xQueueCreate(4, sizeof(QueuedWatering)); // Created before the worker starts.
#endif
    if (pending && reports &&
        xTaskCreatePinnedToCore(transmit, "telemetry", workerStackBytes, nullptr, 1, nullptr, 0) == pdPASS) {
        return Startup::Ready;
    }
    if (pending) {
        vQueueDelete(pending);
        pending = nullptr;
    }
    if (reports) {
        vQueueDelete(reports);
        reports = nullptr;
    }
    return Startup::Unavailable;
}

void TelemetryPublisher::submit(const SensorSnapshot& snapshot) {
    if (pending) {
        uint32_t revision = latestPumpRevision.load(std::memory_order_relaxed);
        if (snapshot.pump != lastSubmittedPump) {
            lastSubmittedPump = snapshot.pump;
            latestPumpRevision.store(++revision, std::memory_order_release);
        }
        const QueuedSnapshot entry{snapshot, revision};
        xQueueOverwrite(pending, &entry);
    }
}

#ifdef ECOLINK_FLOW_EVENTS
void TelemetryPublisher::submitWatering(const Watering& watering) {
    const QueuedWatering item{watering, esp_random()};
    if (waterings && xQueueSend(waterings, &item, 0) != pdTRUE) {
        Serial.println("Watering not queued: four are already waiting.");
    }
}
#endif

void TelemetryPublisher::report() {
    Report report{};
    if (!reports || xQueueReceive(reports, &report, 0) != pdTRUE) {
        return;
    }
    if (report.notice == Notice::WaitingForClock) {
        Serial.println("Telemetry waiting for UTC time for HTTPS.");
    } else if (report.notice == Notice::PayloadTooLarge) {
        Serial.println("Telemetry payload exceeded its buffer.");
    } else {
        Serial.printf("Telemetry %s (HTTP %u, minimum retry ms=%lu).\r\n",
                      outcomeLabel(report.outcome), report.status,
                      static_cast<unsigned long>(report.retryMs));
    }
}
