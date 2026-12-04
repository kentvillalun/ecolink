#include "WaterFlowSensor.h"

#include <Arduino.h>
#include <driver/pcnt.h>
#include <cmath>

namespace {
constexpr pcnt_unit_t flowCounter = PCNT_UNIT_0;
constexpr int16_t counterLimit = INT16_MAX;
constexpr uint32_t counterPollIntervalMs = 1000;
// 30 L/min at 450 pulses/L is 225 Hz, well below one wrap in 100 seconds.
constexpr uint32_t maxCounterPollGapMs = 100000;
}

WaterFlowSensor::WaterFlowSensor(uint8_t pin, uint32_t sampleIntervalMs, double pulsesPerLitre)
    : pin_(pin), sampleIntervalMs_(sampleIntervalMs == 0 ? 1 : sampleIntervalMs),
      pulsesPerLitre_(pulsesPerLitre) {}

bool WaterFlowSensor::begin() {
    pcnt_config_t config{};
    config.pulse_gpio_num = pin_;
    config.ctrl_gpio_num = PCNT_PIN_NOT_USED;
    config.lctrl_mode = PCNT_MODE_KEEP;
    config.hctrl_mode = PCNT_MODE_KEEP;
    config.pos_mode = PCNT_COUNT_INC;
    config.neg_mode = PCNT_COUNT_DIS;
    config.counter_h_lim = counterLimit;
    config.counter_l_lim = -1;
    config.unit = flowCounter;
    config.channel = PCNT_CHANNEL_0;

    // The hardware glitch filter drops pulses shorter than 1023 APB cycles (~13 us),
    // such as pump motor noise. Real flow pulses last milliseconds.
    counterReady_ = pcnt_unit_config(&config) == ESP_OK &&
                    pcnt_set_filter_value(flowCounter, 1023) == ESP_OK &&
                    pcnt_filter_enable(flowCounter) == ESP_OK &&
                    pcnt_counter_pause(flowCounter) == ESP_OK &&
                    pcnt_counter_clear(flowCounter) == ESP_OK &&
                    pcnt_counter_resume(flowCounter) == ESP_OK;
    lastReportMs_ = lastPollMs_ = millis();
    lastCount_ = 0;
    windowPulses_ = totalPulses_ = 0;
    baselineValid_ = windowComplete_ = totalComplete_ = counterReady_;
    return counterReady_;
}

bool WaterFlowSensor::calibrationValid() const {
    return std::isfinite(pulsesPerLitre_) && pulsesPerLitre_ > 0.0;
}

bool WaterFlowSensor::Reading::isFresh(uint32_t now, uint32_t maxAgeMs) const {
    return flowValid && now - sampledAtMs < maxAgeMs;
}

bool WaterFlowSensor::readCounter(int16_t& count) const {
    return counterReady_ && pcnt_get_counter_value(flowCounter, &count) == ESP_OK &&
           count >= 0 && count < counterLimit;
}

void WaterFlowSensor::reconfigureCalibration(uint32_t now, double pulsesPerLitre) {
    pulsesPerLitre_ = pulsesPerLitre;
    // Start a new volume total and window at the current hardware count.
    lastCount_ = 0;
    baselineValid_ = windowComplete_ = totalComplete_ = readCounter(lastCount_);
    windowPulses_ = totalPulses_ = 0;
    lastPollMs_ = lastReportMs_ = now;
}

void WaterFlowSensor::pollCounter(uint32_t now) {
    int16_t count = 0;
    const bool snapshotValid = readCounter(count);
    if (snapshotValid && baselineValid_ && now - lastPollMs_ < maxCounterPollGapMs) {
        // Read the hardware register without pausing or clearing it. At the high
        // limit PCNT resets to zero, so account for one possible wrap per poll.
        const uint32_t delta = count >= lastCount_ ? count - lastCount_
                                                  : counterLimit - lastCount_ + count;
        windowPulses_ += delta;
    } else {
        windowComplete_ = false;
    }
    lastCount_ = count;
    lastPollMs_ = now;
    baselineValid_ = snapshotValid;
}

bool WaterFlowSensor::update(uint32_t now, Reading& reading) {
    const uint32_t elapsedMs = now - lastReportMs_;
    const bool reportDue = elapsedMs >= sampleIntervalMs_;
    if (reportDue || now - lastPollMs_ >= counterPollIntervalMs) {
        pollCounter(now);
    }
    if (!reportDue) {
        return false;
    }

    const bool pulsesValid = windowComplete_;
    totalComplete_ = totalComplete_ && pulsesValid && windowPulses_ <= UINT64_MAX - totalPulses_;
    if (totalComplete_) {
        totalPulses_ += windowPulses_;
    }

    double flowRate = NAN;
    double totalLitres = NAN;
    if (calibrationValid()) {
        if (pulsesValid) {
            flowRate = (static_cast<double>(windowPulses_) * (60000.0 / elapsedMs)) / pulsesPerLitre_;
        }
        if (totalComplete_) {
            totalLitres = static_cast<double>(totalPulses_) / pulsesPerLitre_;
        }
    }

    const bool flowValid = std::isfinite(flowRate);
    const bool volumeValid = std::isfinite(totalLitres);
    reading = {windowPulses_, totalPulses_, elapsedMs, now,
               flowValid ? flowRate : NAN, volumeValid ? totalLitres : NAN,
               pulsesValid, flowValid, volumeValid};
    windowPulses_ = 0;
    windowComplete_ = baselineValid_;
    lastReportMs_ = now;
    return true;
}
