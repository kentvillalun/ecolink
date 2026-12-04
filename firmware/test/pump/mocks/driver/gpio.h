#pragma once

#include <cstdint>

enum gpio_num_t { GPIO_NUM_25 = 25 };
constexpr int GPIO_MODE_OUTPUT = 1;
constexpr int ESP_OK = 0;

int gpio_set_level(gpio_num_t pin, uint32_t level);
int gpio_set_direction(gpio_num_t pin, int mode);
