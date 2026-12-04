#include "SoilMoistureSensor.h"

#include <Arduino.h>

SoilMoistureSensor::SoilMoistureSensor(
    uint8_t pin, uint32_t sampleIntervalMs, int dryRaw, int wetRaw)
    : pin_(pin), sampleIntervalMs_(sampleIntervalMs), dryRaw_(dryRaw), wetRaw_(wetRaw) {}

void SoilMoistureSensor::begin(uint32_t now) {
    pinMode(pin_, INPUT);
    analogSetPinAttenuation(pin_, ADC_11db);
    lastSampleMs_ = now;
    sampleSum_ = 0;
    sampleCount_ = 0;
}

bool SoilMoistureSensor::calibrationValid() const {
    return wetRaw_ >= 0 && dryRaw_ <= maxRaw && dryRaw_ > wetRaw_;
}

bool SoilMoistureSensor::update(uint32_t now, Reading& reading) {
    if (now - lastSampleMs_ < sampleIntervalMs_) {
        return false;
    }
    lastSampleMs_ = now;

    const int raw = analogRead(pin_);
    if (raw < 0 || raw > maxRaw) {
        sampleSum_ = 0;
        sampleCount_ = 0;
        reading = {-1, 0.0f, false};
        return true;
    }

    sampleSum_ += raw;
    if (++sampleCount_ < samplesPerReading) {
        return false;
    }

    const int averageRaw = (sampleSum_ + samplesPerReading / 2) / samplesPerReading;
    sampleSum_ = 0;
    sampleCount_ = 0;
    reading = {averageRaw, 0.0f, calibrationValid()};
    if (reading.valid) {
        const float percent = 100.0f * (dryRaw_ - averageRaw) / (dryRaw_ - wetRaw_);
        reading.percent = constrain(percent, 0.0f, 100.0f);
    }
    return true;
}
