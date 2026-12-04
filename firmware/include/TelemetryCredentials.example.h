#pragma once

namespace TelemetryCredentials {
constexpr bool enabled = false;
constexpr char host[] = "test.example.invalid";
constexpr unsigned short port = 443;
constexpr bool https = true;
constexpr bool allowPlainHttpForTest = false;
constexpr char deviceKey[] = "";
constexpr char trustedCaPem[] = "";
constexpr char ntpServer[] = ""; // Authorized time source for HTTPS.
}
