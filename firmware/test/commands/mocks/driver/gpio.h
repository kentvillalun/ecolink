#pragma once

#include "../../../pump/mocks/driver/gpio.h"

constexpr int GPIO_MODE_INPUT = 2;
constexpr int GPIO_PULLUP_DISABLE = 0;
constexpr int GPIO_PULLDOWN_DISABLE = 0;
constexpr int GPIO_INTR_DISABLE = 0;

struct gpio_config_t {
    uint64_t pin_bit_mask;
    int mode, pull_up_en, pull_down_en, intr_type;
};

int gpio_config(const gpio_config_t* config);
