#include "TelemetryHttp.h"
#include "DeviceApiResponse.h"

#include <Arduino.h>
#include <WiFiClient.h>
#include <WiFiClientSecure.h>
#include <http_parser.h>
#include <mbedtls/x509_crt.h>
#include <sys/time.h>
#include <cstdio>
#include <cstring>
#include <ctime>

namespace {
constexpr int32_t connectTimeoutMs = 5000;
constexpr unsigned long handshakeTimeoutSeconds = 8;
constexpr uint32_t responseTimeoutMs = 8000;
constexpr size_t maxResponseBytes = 6144;
constexpr time_t earliestValidUtc = 1704067200;
constexpr uint32_t minimumRateLimitSeconds = 10;
constexpr uint32_t maximumRateLimitSeconds = 300;
constexpr char readingsPath[] = "/device/readings";

struct Response {
    char body[DeviceApi::maxResponseBodyBytes]{};
    char header[12]{};
    size_t bodyLength = 0;
    size_t headerLength = 0;
    uint32_t retrySeconds = 0;
    bool inValue = false;
    bool retryHeader = false;
    bool retryDigits = false;
    bool retryValid = false;
    bool complete = false;
};

int onHeaderField(http_parser* parser, const char* data, size_t length) {
    auto& response = *static_cast<Response*>(parser->data);
    if (response.inValue) {
        response.headerLength = 0;
        response.inValue = false;
    }
    for (size_t i = 0; i < length && response.headerLength < sizeof(response.header); ++i) {
        const char ch = data[i];
        response.header[response.headerLength++] = ch >= 'A' && ch <= 'Z' ? ch + ('a' - 'A') : ch;
    }
    return 0;
}

int onHeaderValue(http_parser* parser, const char* data, size_t length) {
    auto& response = *static_cast<Response*>(parser->data);
    if (!response.inValue) {
        response.retryHeader = response.headerLength == 11 &&
                               std::memcmp(response.header, "retry-after", 11) == 0;
        if (response.retryHeader) {
            response.retrySeconds = 0;
            response.retryDigits = false;
            response.retryValid = true;
        }
        response.inValue = true;
    }
    if (response.retryHeader) {
        for (size_t i = 0; i < length; ++i) {
            if (data[i] < '0' || data[i] > '9') {
                response.retryValid = false;
                break;
            }
            response.retryDigits = true;
            if (response.retrySeconds < maximumRateLimitSeconds) {
                response.retrySeconds = response.retrySeconds * 10 + (data[i] - '0');
            }
        }
    }
    return 0;
}

int onHeadersComplete(http_parser* parser) {
    return parser->status_code == 200 ? 0 : 1; // Error responses need only the status and headers.
}

int onBody(http_parser* parser, const char* data, size_t length) {
    auto& response = *static_cast<Response*>(parser->data);
    if (length > sizeof(response.body) - response.bodyLength) {
        return 1;
    }
    std::memcpy(response.body + response.bodyLength, data, length);
    response.bodyLength += length;
    return 0;
}

int onComplete(http_parser* parser) {
    static_cast<Response*>(parser->data)->complete = true;
    http_parser_pause(parser, 1);
    return 0;
}

DeviceApi::Clock responseClock(bool https) {
    timeval now{};
    if (!https || gettimeofday(&now, nullptr) != 0 || now.tv_sec < earliestValidUtc) {
        return {false, 0};
    }
    return {true, static_cast<uint64_t>(now.tv_sec) * 1000 + static_cast<uint64_t>(now.tv_usec / 1000)};
}

TelemetryResult classify(unsigned status, const Response& response, bool https) {
    if (status == 200) {
        DeviceApi::DeviceApiResponse parsed;
        const auto result = DeviceApi::parseResponse(response.body, response.bodyLength,
                                                     responseClock(https), parsed);
        if (result == DeviceApi::ParseStatus::Valid) {
            // The transport returns configuration only. Commands end at the parser.
            return {TelemetryOutcome::Success, status, 0, &parsed.config};
        }
        return {TelemetryOutcome::Malformed, status, 0};
    }
    if (status == 401 || status == 403) {
        return {TelemetryOutcome::AuthenticationRejected, status, 0};
    }
    if (status == 429) {
        uint32_t seconds = response.retryValid && response.retryDigits ? response.retrySeconds : 60;
        seconds = constrain(seconds, minimumRateLimitSeconds, maximumRateLimitSeconds);
        return {TelemetryOutcome::RateLimited, status, seconds * 1000};
    }
    if (status >= 500 && status <= 599) {
        return {TelemetryOutcome::ServerError, status, 0};
    }
    return {TelemetryOutcome::Rejected, status, 0};
}

uint64_t dateCode(const mbedtls_x509_time& date) {
    return ((((static_cast<uint64_t>(date.year) * 100 + date.mon) * 100 + date.day) * 100 +
              date.hour) * 100 + date.min) * 100 + date.sec;
}

bool validCertificateDates(const mbedtls_x509_crt* certificate, uint64_t now) {
    if (!certificate) {
        return false;
    }
    for (auto* item = certificate; item; item = item->next) {
        if (now < dateCode(item->valid_from) || now > dateCode(item->valid_to)) {
            return false;
        }
    }
    return true;
}

bool validTlsDates(WiFiClientSecure& client, const char* caPem) {
    const time_t epoch = time(nullptr);
    struct tm utc{};
    if (epoch < earliestValidUtc || !gmtime_r(&epoch, &utc)) {
        return false;
    }
    const uint64_t now = dateCode({utc.tm_year + 1900, utc.tm_mon + 1, utc.tm_mday,
                                   utc.tm_hour, utc.tm_min, utc.tm_sec});
    // The pinned ESP32 SDK lacks certificate date checking, so check the peer
    // chain and configured trust anchor explicitly before writing credentials.
    mbedtls_x509_crt anchor;
    mbedtls_x509_crt_init(&anchor);
    const bool valid = mbedtls_x509_crt_parse(&anchor, reinterpret_cast<const unsigned char*>(caPem),
                                             std::strlen(caPem) + 1) == 0 &&
                       validCertificateDates(&anchor, now) &&
                       validCertificateDates(client.getPeerCertificate(), now);
    mbedtls_x509_crt_free(&anchor);
    return valid;
}

TelemetryResult exchange(Client& client, const TelemetryEndpoint& endpoint, const char* path,
                         const char* body, size_t length, TelemetryDispatchGuard dispatch) {
    char headers[768];
    const int headerLength = std::snprintf(
        headers, sizeof(headers),
        "POST %s HTTP/1.1\r\nHost: %s:%u\r\nContent-Type: application/json\r\n"
        "Accept: application/json\r\nConnection: close\r\nx-device-key: %s\r\nContent-Length: %u\r\n\r\n",
        path, endpoint.host, static_cast<unsigned>(endpoint.port), endpoint.deviceKey,
        static_cast<unsigned>(length));
    if (headerLength <= 0 || static_cast<size_t>(headerLength) >= sizeof(headers)) {
        return {TelemetryOutcome::NetworkError, 0, 0};
    }
    // This check is the dispatch point. Once a write starts, the server may see it.
    if (!dispatch.current()) {
        return {TelemetryOutcome::Superseded, 0, 0};
    }
    if (client.write(reinterpret_cast<const uint8_t*>(headers), headerLength) != static_cast<size_t>(headerLength) ||
        client.write(reinterpret_cast<const uint8_t*>(body), length) != length) {
        return {TelemetryOutcome::NetworkError, 0, 0};
    }

    Response response;
    http_parser parser{};
    http_parser_init(&parser, HTTP_RESPONSE);
    parser.data = &response;
    http_parser_settings settings{};
    settings.on_header_field = onHeaderField;
    settings.on_header_value = onHeaderValue;
    settings.on_headers_complete = onHeadersComplete;
    settings.on_body = onBody;
    settings.on_message_complete = onComplete;

    const uint32_t started = millis();
    size_t received = 0;
    while (millis() - started < responseTimeoutMs) {
        char chunk[256];
        const int available = client.available();
        if (available <= 0) {
            if (!client.connected() && client.available() <= 0) {
                http_parser_execute(&parser, &settings, "", 0);
                break;
            }
            delay(1); // Only the network task waits.
            continue;
        }
        const int count = client.read(reinterpret_cast<uint8_t*>(chunk),
                                      available < static_cast<int>(sizeof(chunk)) ? available : sizeof(chunk));
        if (count <= 0) {
            break;
        }
        received += count;
        if (received > maxResponseBytes) {
            return {TelemetryOutcome::Malformed, parser.status_code, 0};
        }
        http_parser_execute(&parser, &settings, chunk, count);
        if (response.complete || HTTP_PARSER_ERRNO(&parser) != HPE_OK) {
            break;
        }
    }
    if (response.complete) {
        // Only the readings reply carries configuration. For events, 200 is enough.
        if (parser.status_code == 200 && std::strcmp(path, readingsPath) != 0) {
            return {TelemetryOutcome::Success, 200, 0};
        }
        return classify(parser.status_code, response, endpoint.https);
    }
    const bool malformed = received != 0 && HTTP_PARSER_ERRNO(&parser) != HPE_OK;
    return {malformed ? TelemetryOutcome::Malformed : TelemetryOutcome::NetworkError,
            parser.status_code, 0};
}
}

bool validTelemetryEndpoint(const TelemetryEndpoint& endpoint) {
#if defined(ECOLINK_PHYSICAL_BUILD) || defined(ECOLINK_PHYSICAL_WIFI)
    if (!endpoint.https || endpoint.allowPlainHttpForTest) {
        return false;
    }
#endif
    const size_t hostLength = std::strlen(endpoint.host);
    const size_t keyLength = std::strlen(endpoint.deviceKey);
    if (hostLength == 0 || hostLength > 253 || keyLength == 0 || keyLength > 256 || endpoint.port == 0 ||
        (endpoint.https ? endpoint.trustedCaPem[0] == '\0' : !endpoint.allowPlainHttpForTest)) {
        return false;
    }
    for (const char* p = endpoint.host; *p; ++p) {
        if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') ||
              (*p >= '0' && *p <= '9') || *p == '.' || *p == '-')) {
            return false;
        }
    }
    for (const char* p = endpoint.deviceKey; *p; ++p) {
        if (*p < '!' || *p > '~') {
            return false;
        }
    }
    return true;
}

namespace {
TelemetryResult post(const TelemetryEndpoint& endpoint, const char* path, const char* body, size_t length,
                     TelemetryDispatchGuard dispatch) {
    if (!dispatch.current()) {
        return {TelemetryOutcome::Superseded, 0, 0};
    }
    if (!validTelemetryEndpoint(endpoint)) {
        return {TelemetryOutcome::Rejected, 0, 0};
    }
    if (endpoint.https) {
        WiFiClientSecure client;
        client.setCACert(endpoint.trustedCaPem);
        client.setHandshakeTimeout(handshakeTimeoutSeconds);
        if (!client.connect(endpoint.host, endpoint.port, connectTimeoutMs) ||
            !validTlsDates(client, endpoint.trustedCaPem)) {
            return {dispatch.current() ? TelemetryOutcome::TlsError : TelemetryOutcome::Superseded, 0, 0};
        }
        return exchange(client, endpoint, path, body, length, dispatch);
    }
    WiFiClient client;
    if (!client.connect(endpoint.host, endpoint.port, connectTimeoutMs)) {
        return {dispatch.current() ? TelemetryOutcome::NetworkError : TelemetryOutcome::Superseded, 0, 0};
    }
    return exchange(client, endpoint, path, body, length, dispatch);
}
}

TelemetryResult postTelemetry(const TelemetryEndpoint& endpoint, const char* body, size_t length,
                              TelemetryDispatchGuard dispatch) {
    return post(endpoint, readingsPath, body, length, dispatch);
}

TelemetryResult postWateringEvent(const TelemetryEndpoint& endpoint, const char* body, size_t length) {
    return post(endpoint, "/device/events", body, length, {nullptr, 0});
}
