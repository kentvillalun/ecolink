#pragma once

namespace TelemetryCredentials {
constexpr bool enabled = false;
constexpr char host[] = ""; // Authorized backend DNS hostname, without a scheme or path.
constexpr unsigned short port = 443;
constexpr bool https = true;
constexpr bool allowPlainHttpForTest = false;
constexpr char deviceKey[] = "";
constexpr char trustedCaPem[] = "";
constexpr char ntpServer[] = ""; // Authorized time source for HTTPS.
}
