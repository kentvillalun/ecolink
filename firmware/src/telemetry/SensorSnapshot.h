#pragma once

#include <stdint.h>

#include "sensors/DHT22Sensor.h"
#include "sensors/SoilMoistureSensor.h"
#include "sensors/WaterFlowSensor.h"
#include "PumpTelemetry.h"

enum class MeasurementStatus { Unavailable, Invalid, Stale, Valid };

template <typename T>
struct SnapshotMeasurement {
    T value{};
    uint32_t sampledAtMs = 0;
    MeasurementStatus status = MeasurementStatus::Unavailable;

    SnapshotMeasurement() = default;
    SnapshotMeasurement(T sample, uint32_t sampledAt, bool valid)
        : value(sample), sampledAtMs(sampledAt),
          status(valid ? MeasurementStatus::Valid : MeasurementStatus::Invalid) {}

    SnapshotMeasurement withFreshness(uint32_t now, uint32_t maxAgeMs) const {
        auto measurement = *this;
        if (status == MeasurementStatus::Valid && now - sampledAtMs >= maxAgeMs) {
            measurement.status = MeasurementStatus::Stale;
        }
        return measurement;
    }
};

struct SensorFreshnessLimits {
    uint32_t soilMs;
    uint32_t dhtMs;
    uint32_t flowMs;
};

struct SensorSnapshot {
    uint32_t createdAtMs;
    SnapshotMeasurement<int> soilRaw;
    SnapshotMeasurement<float> soilMoisturePercent;
    SnapshotMeasurement<float> temperatureC;
    SnapshotMeasurement<float> humidityPercent;
    SnapshotMeasurement<double> flowRateLpm;
    SnapshotMeasurement<double> totalLitres;
    PumpTelemetryState pump;
};

class SensorSnapshotStore {
public:
    void record(const SoilMoistureSensor::Reading& reading, uint32_t sampledAtMs);
    void record(const DHT22Sensor::Reading& reading);
    void record(const WaterFlowSensor::Reading& reading);
    void invalidateSoil();
    void invalidateFlow();
    SensorSnapshot capture(uint32_t now, const SensorFreshnessLimits& limits,
                           PumpTelemetryState pump = PumpTelemetryState::Idle) const;

private:
    SensorSnapshot latest_{};
};
