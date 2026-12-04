#pragma once

#include <stdint.h>

#ifdef ECOLINK_PHYSICAL_WIFI
#include "WifiCredentials.local.h"
#else
namespace WifiCredentials {
constexpr char ssid[] = "Wokwi-GUEST";
constexpr char password[] = "";
}
#endif

namespace WifiConfig {
#ifdef ECOLINK_PHYSICAL_WIFI
constexpr int32_t channel = 0; // Scan for the configured access point.
#else
constexpr int32_t channel = 6; // Wokwi-GUEST.
#endif
constexpr uint32_t connectTimeoutMs = 15000;
constexpr uint32_t retryDelayMs = 5000;
}
