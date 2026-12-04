#include "PumpOutput.h"
#include "PumpSimulationBuild.h"

#include <driver/gpio.h>

#ifdef ECOLINK_PUMP_SIM
PumpOutput::PumpOutput(uint8_t pin, Polarity polarity) : pin_(pin), polarity_(polarity) {}

uint32_t PumpOutput::level(bool on) const {
    return on == (polarity_ == Polarity::ActiveHigh) ? 1 : 0;
}

bool PumpOutput::begin() {
    const auto pin = static_cast<gpio_num_t>(pin_);
    on_ = false;
    ready_ = gpio_set_level(pin, level(false)) == ESP_OK &&
             gpio_set_direction(pin, GPIO_MODE_OUTPUT) == ESP_OK;
    levelKnown_ = ready_;
    return ready_;
}

bool PumpOutput::apply(bool on) {
    if (!ready_) {
        return false;
    }
    if (levelKnown_ && on == on_) {
        return true;
    }
    if (gpio_set_level(static_cast<gpio_num_t>(pin_), level(on)) != ESP_OK) {
        levelKnown_ = false;
        return false;
    }
    on_ = on;
    levelKnown_ = true;
    return true;
}
#else
#include "BoardConfig.h"

bool initializeInactivePumpPin() {
    gpio_config_t config{};
    config.pin_bit_mask = uint64_t{1} << BoardConfig::pumpControlPin;
    config.mode = GPIO_MODE_INPUT;
    config.pull_up_en = GPIO_PULLUP_DISABLE;
    config.pull_down_en = GPIO_PULLDOWN_DISABLE;
    config.intr_type = GPIO_INTR_DISABLE;
    return gpio_config(&config) == ESP_OK;
}
#endif
