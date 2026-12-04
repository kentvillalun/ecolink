#include "DHT22Sensor.h"

#include <Arduino.h>
#include <cmath>

namespace {
constexpr uint32_t minimumSampleIntervalMs = 2000;
}

DHT22Sensor::DHT22Sensor(uint8_t pin, uint32_t sampleIntervalMs)
    : sensor_(pin, DHT22),
      sampleIntervalMs_(sampleIntervalMs < minimumSampleIntervalMs
                            ? minimumSampleIntervalMs : sampleIntervalMs) {}

void DHT22Sensor::begin(uint32_t now) {
    sensor_.begin();
    lastAttemptMs_ = now;
}

bool DHT22Sensor::Reading::isFresh(uint32_t now, uint32_t maxAgeMs) const {
    return (temperatureValid || humidityValid) && now - sampledAtMs < maxAgeMs;
}

bool DHT22Sensor::update(uint32_t now, Reading& reading) {
    if (now - lastAttemptMs_ < sampleIntervalMs_) {
        return false;
    }
    lastAttemptMs_ = now;

    // Start a new transaction. Read humidity from the same frame via Adafruit's cache.
    const float temperatureC = sensor_.readTemperature(false, true);
    const float humidityPercent = sensor_.readHumidity();
    const bool temperatureValid = std::isfinite(temperatureC) &&
                                  temperatureC >= -40.0f && temperatureC <= 80.0f;
    const bool humidityValid = std::isfinite(humidityPercent) &&
                               humidityPercent >= 0.0f && humidityPercent <= 100.0f;
    reading = {temperatureValid ? temperatureC : NAN, humidityValid ? humidityPercent : NAN,
               temperatureValid, humidityValid, millis()};
    return true;
}
