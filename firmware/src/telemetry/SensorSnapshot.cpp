#include "SensorSnapshot.h"

void SensorSnapshotStore::record(const SoilMoistureSensor::Reading& reading, uint32_t sampledAtMs) {
    latest_.soilRaw = {reading.raw, sampledAtMs, reading.raw >= 0};
    latest_.soilMoisturePercent = {reading.percent, sampledAtMs, reading.valid};
}

void SensorSnapshotStore::record(const DHT22Sensor::Reading& reading) {
    latest_.temperatureC = {reading.temperatureC, reading.sampledAtMs, reading.temperatureValid};
    latest_.humidityPercent = {reading.humidityPercent, reading.sampledAtMs, reading.humidityValid};
}

void SensorSnapshotStore::record(const WaterFlowSensor::Reading& reading) {
    latest_.flowRateLpm = {reading.flowRateLpm, reading.sampledAtMs, reading.flowValid};
    latest_.totalLitres = {reading.totalLitres, reading.sampledAtMs, reading.volumeValid};
}

void SensorSnapshotStore::invalidateSoil() {
    latest_.soilRaw = {};
    latest_.soilMoisturePercent = {};
}

void SensorSnapshotStore::invalidateFlow() {
    latest_.flowRateLpm = {};
    latest_.totalLitres = {};
}

SensorSnapshot SensorSnapshotStore::capture(uint32_t now, const SensorFreshnessLimits& limits,
                                            PumpTelemetryState pump) const {
    return {now, latest_.soilRaw.withFreshness(now, limits.soilMs),
            latest_.soilMoisturePercent.withFreshness(now, limits.soilMs),
            latest_.temperatureC.withFreshness(now, limits.dhtMs),
            latest_.humidityPercent.withFreshness(now, limits.dhtMs),
            latest_.flowRateLpm.withFreshness(now, limits.flowMs),
            latest_.totalLitres.withFreshness(now, limits.flowMs), pump};
}
