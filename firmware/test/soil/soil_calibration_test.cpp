#include <Arduino.h>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "BoardConfig.h"
#include "sensors/SoilMoistureSensor.h"
#include "telemetry/SensorSnapshot.h"
#include "telemetry/TelemetryPreview.h"

namespace {
int adcValue = 0;
unsigned adcReads = 0;
constexpr SoilMoistureSensor::ElectricalRange electricalRange{
    BoardConfig::soilElectricalMinRaw, BoardConfig::soilElectricalMaxRaw
};
constexpr SensorFreshnessLimits freshnessLimits{
    BoardConfig::soilFreshnessMs, BoardConfig::dhtFreshnessMs, BoardConfig::flowFreshnessMs
};

void check(bool condition, const char* message) {
    if (!condition) {
        std::fprintf(stderr, "%s\n", message);
        std::exit(1);
    }
}

SoilMoistureSensor::Reading sample(SoilMoistureSensor& sensor, uint32_t& now, int raw) {
    adcValue = raw;
    SoilMoistureSensor::Reading reading{};
    const unsigned readsBefore = adcReads;
    for (unsigned n = 1; n <= 8; ++n) {
        check(!sensor.update(now + 249, reading), "An ADC sample was taken before 250 ms");
        now += 250;
        check(sensor.update(now, reading) == (n == 8), "Expected one report after eight ADC samples");
    }
    check(adcReads - readsBefore == 8, "Expected eight ADC reads");
    return reading;
}

SoilMoistureSensor::Reading invalidSample(SoilMoistureSensor& sensor, uint32_t& now, int raw) {
    adcValue = raw;
    now += 250;
    SoilMoistureSensor::Reading reading{};
    check(sensor.update(now, reading) && !reading.valid && reading.raw == -1,
          "Expected an invalid reading immediately on the rejected ADC sample");
    return reading;
}

void checkNullTelemetry(const SensorSnapshot& snapshot, MeasurementStatus expectedStatus) {
    check(snapshot.soilRaw.status == expectedStatus && snapshot.soilMoisturePercent.status == expectedStatus,
          "Unexpected soil snapshot status");
    Print json;
    writeTelemetryJson(json, snapshot);
    check(json.output.find("\"soilRaw\":null,\"soilMoisturePercent\":null,") != std::string::npos,
          "An invalid or stale soil reading must send null raw and moisture values");
}

void testDisconnectionAndRecovery(SoilMoistureSensor& sensor, uint32_t& now) {
    SensorSnapshotStore snapshots;
    const auto connected = sample(sensor, now, 2100);
    snapshots.record(connected, now);
    check(snapshots.capture(now + BoardConfig::soilFreshnessMs - 1, freshnessLimits)
              .soilMoisturePercent.status == MeasurementStatus::Valid, "Reading staled early");
    checkNullTelemetry(snapshots.capture(now + BoardConfig::soilFreshnessMs, freshnessLimits),
                       MeasurementStatus::Stale);

    adcValue = 3500;
    SoilMoistureSensor::Reading partial{};
    for (unsigned n = 0; n < 7; ++n) {
        now += 250;
        check(!sensor.update(now, partial), "Partial averaging window produced an early reading");
    }
    const auto disconnected = invalidSample(sensor, now, 0);
    snapshots.record(disconnected, now);
    checkNullTelemetry(snapshots.capture(now, freshnessLimits), MeasurementStatus::Invalid);
    const auto stillDisconnected = invalidSample(sensor, now, 0);
    snapshots.record(stillDisconnected, now);
    checkNullTelemetry(snapshots.capture(now, freshnessLimits), MeasurementStatus::Invalid);

    const auto recovered = sample(sensor, now, 1800);
    check(recovered.valid && recovered.raw == 1800,
          "Recovery must take eight clean samples and discard the old partial window");
    snapshots.record(recovered, now);
    check(snapshots.capture(now, freshnessLimits).soilMoisturePercent.status == MeasurementStatus::Valid,
          "Fresh recovered soil reading must replace the invalid snapshot");
}
}

void pinMode(uint8_t pin, int mode) {
    check(pin == 34 && mode == INPUT, "Expected GPIO 34 input");
}

void analogSetPinAttenuation(uint8_t pin, int attenuation) {
    check(pin == 34 && attenuation == ADC_11db, "Expected GPIO 34 with ADC_11db attenuation");
}

int analogRead(uint8_t pin) {
    check(pin == 34, "Unexpected soil ADC pin");
    ++adcReads;
    return adcValue;
}

void Print::printf(const char* format, ...) {
    char buffer[128];
    va_list args;
    va_start(args, format);
    const int length = std::vsnprintf(buffer, sizeof(buffer), format, args);
    va_end(args);
    check(length >= 0 && static_cast<unsigned>(length) < sizeof(buffer), "Serial mock buffer overflow");
    output.append(buffer, length);
}

int main() {
    const auto& calibration = BoardConfig::soilCalibration;
    struct TestPoint { int raw; float percent; };
#ifdef ECOLINK_PHYSICAL_BUILD
    check(std::strcmp(calibration.label, "measured-physical") == 0, "Wrong physical calibration profile");
    const TestPoint points[] = {{3300, 0}, {3070, 10}, {2610, 30}, {2150, 50},
                               {1920, 60}, {1460, 80}, {1000, 100}};
#else
    check(std::strcmp(calibration.label, "provisional-simulation") == 0, "Wrong simulation calibration profile");
    const TestPoint points[] = {{3000, 0}, {2820, 10}, {2460, 30}, {2100, 50},
                               {1920, 60}, {1560, 80}, {1200, 100}};
#endif
    check(BoardConfig::soilAdcBits == 12 && BoardConfig::soilSampleIntervalMs == 250,
          "Unexpected ADC resolution or sampling interval");
    SoilMoistureSensor sensor(BoardConfig::soilPin, BoardConfig::soilSampleIntervalMs,
                              calibration.dryRaw, calibration.wetRaw, electricalRange);
    uint32_t now = UINT32_MAX - 125;
    sensor.begin(now);
    check(sensor.calibrationValid(), "Selected calibration is invalid");
    for (const auto& point : points) {
        const auto reading = sample(sensor, now, point.raw);
        if (!(reading.valid && reading.raw == point.raw && reading.percent == point.percent)) {
            std::fprintf(stderr, "%s ADC %d expected %.0f%%, got %.6f%%\n", calibration.label,
                         point.raw, point.percent, reading.percent);
            return 1;
        }
        std::printf("%s ADC %d = %.0f%%\n", calibration.label, reading.raw, reading.percent);
    }

    check(electricalRange.minRaw == 100 && electricalRange.maxRaw == 4000, "Unexpected electrical limits");
    const auto dryClamp = sample(sensor, now, electricalRange.maxRaw);
    const auto wetClamp = sample(sensor, now, electricalRange.minRaw);
    check(dryClamp.valid && dryClamp.raw == 4000 && dryClamp.percent == 0.0f, "Dry clamp failed");
    check(wetClamp.valid && wetClamp.raw == 100 && wetClamp.percent == 100.0f, "Wet clamp failed");

    const int rejectedSamples[] = {-1, 0, 99, 4001, 4095, 4096};
    for (int raw : rejectedSamples) {
        invalidSample(sensor, now, raw);
    }
    testDisconnectionAndRecovery(sensor, now);

    const int invalidEndpoints[][2] = {{1000, 1000}, {1000, 3300}, {3300, -1}, {4096, 1000}};
    for (const auto& endpoints : invalidEndpoints) {
        SoilMoistureSensor invalid(BoardConfig::soilPin, BoardConfig::soilSampleIntervalMs,
                                   endpoints[0], endpoints[1], electricalRange);
        invalid.begin(now);
        const auto reading = sample(invalid, now, 2000);
        check(!invalid.calibrationValid() && !reading.valid && reading.raw == 2000,
              "Invalid calibration must invalidate percentage and retain the averaged raw reading");
    }
    const SoilMoistureSensor::ElectricalRange invalidRanges[] = {{0, 4000}, {100, 4095}, {4000, 100}};
    for (const auto& range : invalidRanges) {
        SoilMoistureSensor invalid(BoardConfig::soilPin, BoardConfig::soilSampleIntervalMs,
                                   calibration.dryRaw, calibration.wetRaw, range);
        invalid.begin(now);
        invalidSample(invalid, now, 2000);
    }
    std::puts("PASS: calibration, electrical boundaries, per-sample disconnect and recovery, null telemetry and rollover.");
}
