#include <Arduino.h>

#include "BoardConfig.h"
#include "irrigation/PumpOutput.h"
#include "irrigation/PumpSimulation.h"

#ifdef ECOLINK_RELAY_TEST
#error "Exclude normal firmware main.cpp from the isolated relay-test image."
#endif

#include "WifiConfig.h"
#include "network/TelemetryPublisher.h"
#include "network/WifiManager.h"
#include "sensors/DHT22Sensor.h"
#include "sensors/SoilMoistureSensor.h"
#include "sensors/WaterFlowSensor.h"
#include "telemetry/SensorSnapshot.h"
#include "telemetry/TelemetryPreview.h"
#include "telemetry/TelemetrySchedule.h"
#include "telemetry/WateringDetector.h"

namespace {
constexpr uint32_t heartbeatIntervalMs = 5000;
uint32_t lastHeartbeatMs = 0;
TelemetrySchedule telemetrySchedule(BoardConfig::snapshotReportIntervalMs);
constexpr SensorFreshnessLimits freshnessLimits{
    BoardConfig::soilFreshnessMs, BoardConfig::dhtFreshnessMs, BoardConfig::flowFreshnessMs
};

SoilMoistureSensor soilSensor(BoardConfig::soilPin, BoardConfig::soilSampleIntervalMs,
                             BoardConfig::soilCalibration.dryRaw, BoardConfig::soilCalibration.wetRaw,
                             {BoardConfig::soilElectricalMinRaw, BoardConfig::soilElectricalMaxRaw});
DHT22Sensor dhtSensor(BoardConfig::dhtPin, BoardConfig::dhtSampleIntervalMs);
WaterFlowSensor flowSensor(BoardConfig::flowPin, BoardConfig::flowSampleIntervalMs,
                           BoardConfig::flowProvisionalPulsesPerLitre);
SensorSnapshotStore sensorSnapshot;
#ifdef ECOLINK_FLOW_EVENTS
WateringDetector wateringDetector;
#endif
#ifdef ECOLINK_PUMP_SIM
PumpSimulation pumpSimulation;
#endif
WifiManager wifiManager(WifiCredentials::ssid, WifiCredentials::password, WifiConfig::channel,
                        WifiConfig::connectTimeoutMs, WifiConfig::retryDelayMs);

void reportWifi(uint32_t now) {
    switch (wifiManager.update(now)) {
        case WifiManager::Event::Connecting:
            Serial.println("Wi-Fi connecting.");
            break;
        case WifiManager::Event::Connected: {
            Serial.print("Wi-Fi connected. IP=");
            Serial.print(wifiManager.localIp());
            const int32_t rssi = wifiManager.signalStrengthDbm();
            if (rssi == 0) {
                Serial.println(" RSSI=unavailable");
            } else {
                Serial.printf(" RSSI=%ld dBm\r\n", static_cast<long>(rssi));
            }
            break;
        }
        case WifiManager::Event::Disconnected:
            Serial.println("Wi-Fi disconnected. Retry scheduled.");
            break;
        case WifiManager::Event::TimedOut:
            Serial.println("Wi-Fi connection timed out. Retry scheduled.");
            break;
        case WifiManager::Event::StationUnavailable:
            Serial.println("Wi-Fi station unavailable. Retry scheduled.");
            break;
        case WifiManager::Event::None:
            break;
    }
}

void reportSoil(uint32_t now) {
    SoilMoistureSensor::Reading reading;
    if (!soilSensor.update(now, reading)) {
        return;
    }
    sensorSnapshot.record(reading, now);
#ifdef ECOLINK_PUMP_SIM
    pumpSimulation.recordSoil(reading.percent, reading.valid, now);
#endif

    Serial.print("Soil moisture raw=");
    if (reading.raw >= 0) {
        Serial.print(reading.raw);
    } else {
        Serial.print("null");
    }
    Serial.print(" moisture=");
    if (reading.valid) {
        Serial.print(reading.percent, 1);
        Serial.print("%");
    } else {
        Serial.print("null");
    }
    const char* calibrationLabel = BoardConfig::soilCalibration.label;
#ifdef ECOLINK_IRRIGATION_CONFIG_SIM
    if (pumpSimulation.usesConfiguredSoilCalibration()) calibrationLabel = "configured-simulation";
#endif
    Serial.printf(" valid=%s calibration=%s\r\n", reading.valid ? "yes" : "no",
                  soilSensor.calibrationValid() ? calibrationLabel : "invalid");
}

void reportDht(uint32_t now) {
    DHT22Sensor::Reading reading;
    if (!dhtSensor.update(now, reading)) {
        return;
    }
    sensorSnapshot.record(reading);

    if (reading.temperatureValid) {
        Serial.printf("DHT22 temperatureC=%.1f valid=yes\r\n", reading.temperatureC);
    } else {
        Serial.println("DHT22 temperatureC=null valid=no");
    }
    if (reading.humidityValid) {
        Serial.printf("DHT22 humidityPercent=%.1f valid=yes\r\n", reading.humidityPercent);
    } else {
        Serial.println("DHT22 humidityPercent=null valid=no");
    }
}

void reportFlow(uint32_t now) {
    WaterFlowSensor::Reading reading;
    if (!flowSensor.update(now, reading)) {
        return;
    }
    sensorSnapshot.record(reading);
#ifdef ECOLINK_FLOW_EVENTS
    Watering watering;
    if (wateringDetector.update(reading.sampledAtMs, reading.flowValid, reading.flowRateLpm,
                                reading.elapsedMs, watering)) {
        Serial.printf("Watering finished: %.3f L in %lu s.\r\n", watering.litres,
                      static_cast<unsigned long>((watering.endedAtMs - watering.startedAtMs) / 1000));
        TelemetryPublisher::submitWatering(watering);
    }
#endif
#ifdef ECOLINK_PUMP_SIM
    pumpSimulation.recordFlow(reading.flowValid && reading.pulsesValid, reading.sampledAtMs,
                              reading.elapsedMs, reading.pulses);
#endif

    Serial.print("Flow pulses=");
    if (reading.pulsesValid) {
        Serial.printf("%llu", static_cast<unsigned long long>(reading.pulses));
    } else {
        Serial.print("null");
    }
    Serial.printf(" elapsedMs=%lu\r\n", static_cast<unsigned long>(reading.elapsedMs));

    Serial.print("Flow L/min=");
    if (reading.flowValid) {
        Serial.printf("%.3f", reading.flowRateLpm);
    } else {
        Serial.print("null");
    }
    Serial.printf(" valid=%s\r\n", reading.flowValid ? "yes" : "no");

    Serial.print("Flow total L=");
    if (reading.volumeValid) {
        Serial.printf("%.3f", reading.totalLitres);
    } else {
        Serial.print("null");
    }
    const char* calibrationLabel = "provisional";
#ifdef ECOLINK_IRRIGATION_CONFIG_SIM
    if (pumpSimulation.usesConfiguredFlowCalibration()) calibrationLabel = "configured-simulation";
#endif
    Serial.printf(" valid=%s calibration=%s\r\n", reading.volumeValid ? "yes" : "no",
                  flowSensor.calibrationValid() ? calibrationLabel : "invalid");
}

PumpTelemetryState currentPumpState() {
#ifdef ECOLINK_PUMP_SIM
    return pumpSimulation.telemetryState();
#else
    return PumpTelemetryState::Idle;
#endif
}
}

void setup() {
#ifdef ECOLINK_PUMP_SIM
    const bool pumpReady = pumpSimulation.begin();
#else
    const bool pumpInputReady = initializeInactivePumpPin();
#endif
    Serial.begin(115200);
    Serial.println("EcoLink firmware initializing.");
    Serial.println("Development phase: 6B.");
    Serial.println("ESP32 initialization successful.");
    analogReadResolution(BoardConfig::soilAdcBits);
    soilSensor.begin(millis());
    Serial.println("Soil moisture acquisition enabled (GPIO 34).");
    dhtSensor.begin(millis());
    Serial.printf("DHT22 acquisition enabled (GPIO %u).\r\n", static_cast<unsigned>(BoardConfig::dhtPin));
    if (flowSensor.begin()) {
        Serial.println("Water flow acquisition enabled (GPIO 26).");
    } else {
        Serial.println("Water flow pulse counter unavailable (GPIO 26).");
    }
    Serial.println("Wi-Fi station mode configured.");
    switch (TelemetryPublisher::begin()) {
        case TelemetryPublisher::Startup::Disabled:
            Serial.println("Telemetry transmission disabled.");
            break;
        case TelemetryPublisher::Startup::Ready:
            Serial.println("Telemetry transmission enabled for configured endpoint.");
            break;
        case TelemetryPublisher::Startup::InvalidConfig:
            Serial.println("Telemetry configuration invalid. Transmission disabled.");
            break;
        case TelemetryPublisher::Startup::Unavailable:
            Serial.println("Telemetry worker unavailable. Transmission disabled.");
            break;
    }
#ifdef ECOLINK_PUMP_SIM
    Serial.println(pumpReady ? "Pump simulation ready on GPIO 25. Disarmed." : "Pump simulation output unavailable.");
#ifdef ECOLINK_AUTO_IRRIGATION_SIM
    if (pumpReady) {
        Serial.println("Automatic irrigation simulation ready. Use arm to enable.");
    }
#ifdef ECOLINK_IRRIGATION_CONFIG_SIM
    if (pumpReady) {
        Serial.println("Configuration simulation ready. Use config demo, config defaults, or config status.");
    }
#endif
#endif
#else
    if (!pumpInputReady) Serial.println("Pump GPIO 25 input configuration failed.");
    Serial.println("Pump control disabled.");
#endif
    Serial.println("EcoLink startup complete.");
    lastHeartbeatMs = millis();
    const auto pump = currentPumpState();
    telemetrySchedule.begin(lastHeartbeatMs, pump);
    printTelemetryPreview(Serial, sensorSnapshot.capture(lastHeartbeatMs, freshnessLimits, pump));
}

void loop() {
#ifdef ECOLINK_PUMP_SIM
    pumpSimulation.tick();
#endif
    const uint32_t now = millis();
    if (now - lastHeartbeatMs >= heartbeatIntervalMs) {
        lastHeartbeatMs = now;
        Serial.println("EcoLink heartbeat.");
    }
    reportSoil(now);
    reportFlow(millis());
    reportDht(millis());
#ifdef ECOLINK_PUMP_SIM
    pumpSimulation.tick();
    pumpSimulation.pollSerial();
#ifdef ECOLINK_IRRIGATION_CONFIG_SIM
    pumpSimulation.applyPendingConfiguration(millis(), soilSensor, flowSensor, sensorSnapshot);
#endif
#ifdef ECOLINK_AUTO_IRRIGATION_SIM
    pumpSimulation.evaluateAutomatic();
#endif
#endif
    const uint32_t snapshotTime = millis();
    const auto pump = currentPumpState();
    const auto report = telemetrySchedule.next(snapshotTime, pump);
    if (report != TelemetrySchedule::Report::None) {
        const auto snapshot = sensorSnapshot.capture(snapshotTime, freshnessLimits, pump);
        TelemetryPublisher::submit(snapshot);
        if (report == TelemetrySchedule::Report::Periodic) {
            printTelemetryPreview(Serial, snapshot);
        } else {
            Serial.println("Pump transition preview:");
            writeTelemetryJson(Serial, snapshot);
            Serial.println();
        }
    }
    reportWifi(millis());
    TelemetryPublisher::report();
}
