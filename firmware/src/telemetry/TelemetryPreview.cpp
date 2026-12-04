#include "TelemetryPreview.h"

#include <Arduino.h>

#include "SensorSnapshot.h"

namespace {
const char* statusLabel(MeasurementStatus status) {
    switch (status) {
        case MeasurementStatus::Valid: return "valid";
        case MeasurementStatus::Unavailable: return "unavailable";
        case MeasurementStatus::Invalid: return "invalid";
        case MeasurementStatus::Stale: return "stale";
    }
    return "invalid";
}

void printNumber(Print& output, int value) {
    output.printf("%d", value);
}

void printNumber(Print& output, float value) {
    output.printf("%.7g", static_cast<double>(value));
}

void printNumber(Print& output, double value) {
    output.printf("%.12g", value);
}

template <typename T>
void printValue(Print& output, const SnapshotMeasurement<T>& measurement) {
    if (measurement.status == MeasurementStatus::Valid) {
        printNumber(output, measurement.value);
    } else {
        output.print("null");
    }
}

template <typename T>
void printDiagnostic(Print& output, const char* name, const SnapshotMeasurement<T>& measurement,
                     uint32_t now) {
    output.printf("%s status=%s", name, statusLabel(measurement.status));
    if (measurement.status == MeasurementStatus::Unavailable) {
        output.println(" sampledAtMs=null ageMs=null");
    } else {
        output.printf(" sampledAtMs=%lu ageMs=%lu\r\n",
                      static_cast<unsigned long>(measurement.sampledAtMs),
                      static_cast<unsigned long>(now - measurement.sampledAtMs));
    }
}

template <typename T>
void printJsonField(Print& output, const char* name, const SnapshotMeasurement<T>& measurement) {
    output.printf("\"%s\":", name);
    printValue(output, measurement);
    output.print(',');
}

void printPumpFields(Print& output, PumpTelemetryState pump) {
    const char* state = "FAULT";
    const char* sourceJson = "null";
    switch (pump) {
        case PumpTelemetryState::Idle: state = "IDLE"; break;
        case PumpTelemetryState::RunningAuto: state = "RUNNING"; sourceJson = "\"AUTO\""; break;
        case PumpTelemetryState::RunningManual: state = "RUNNING"; sourceJson = "\"MANUAL\""; break;
        case PumpTelemetryState::Cooldown: state = "COOLDOWN"; break;
        case PumpTelemetryState::Fault: break;
    }
    output.printf("\"pumpState\":\"%s\",\"pumpSource\":%s", state, sourceJson);
}
}

void printTelemetryPreview(Print& output, const SensorSnapshot& snapshot) {
    const uint32_t now = snapshot.createdAtMs;
    output.printf("Sensor snapshot ms=%lu\r\n", static_cast<unsigned long>(now));
    printDiagnostic(output, "soilRaw", snapshot.soilRaw, now);
    printDiagnostic(output, "soilMoisturePercent", snapshot.soilMoisturePercent, now);
    printDiagnostic(output, "temperatureC", snapshot.temperatureC, now);
    printDiagnostic(output, "humidityPercent", snapshot.humidityPercent, now);
    printDiagnostic(output, "flowRateLpm", snapshot.flowRateLpm, now);
    printDiagnostic(output, "totalLitres", snapshot.totalLitres, now);
    output.print("Local totalLitres=");
    printValue(output, snapshot.totalLitres);
    output.println();

    output.println("Telemetry preview:");
    writeTelemetryJson(output, snapshot);
    output.println();
}

void writeTelemetryJson(Print& output, const SensorSnapshot& snapshot) {
    output.print('{');
    printJsonField(output, "soilRaw", snapshot.soilRaw);
    printJsonField(output, "soilMoisturePercent", snapshot.soilMoisturePercent);
    printJsonField(output, "temperatureC", snapshot.temperatureC);
    printJsonField(output, "humidityPercent", snapshot.humidityPercent);
    printJsonField(output, "flowRateLpm", snapshot.flowRateLpm);
    printPumpFields(output, snapshot.pump);
    output.print('}');
}
