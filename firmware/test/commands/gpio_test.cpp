#include <cstdio>
#include <cstdlib>
#include <driver/gpio.h>
#include "irrigation/PumpOutput.h"

namespace {
unsigned configurations = 0;
bool fail = false;

void check(bool passed) {
    if (!passed) {
        std::fputs("Unexpected pump GPIO operation.\n", stderr);
        std::exit(1);
    }
}
}

int gpio_config(const gpio_config_t* config) {
    check(config->pin_bit_mask == (uint64_t{1} << 25) && config->mode == GPIO_MODE_INPUT &&
          config->pull_up_en == GPIO_PULLUP_DISABLE && config->pull_down_en == GPIO_PULLDOWN_DISABLE &&
          config->intr_type == GPIO_INTR_DISABLE);
    ++configurations;
    return fail ? -1 : ESP_OK;
}

int gpio_set_level(gpio_num_t, uint32_t) { check(false); return -1; }
int gpio_set_direction(gpio_num_t, int) { check(false); return -1; }

int main() {
    check(initializeInactivePumpPin() && configurations == 1);
    fail = true;
    check(!initializeInactivePumpPin() && configurations == 2);
    std::puts("PASS: GPIO 25 configured as input with both pulls disabled and no output fallback.");
}
