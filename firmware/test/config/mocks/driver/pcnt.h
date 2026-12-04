#pragma once

#include <stdint.h>
#include <driver/gpio.h>

enum {
    PCNT_UNIT_0 = 0, PCNT_CHANNEL_0 = 0, PCNT_PIN_NOT_USED = -1,
    PCNT_MODE_KEEP = 0, PCNT_COUNT_INC = 1, PCNT_COUNT_DIS = 0
};

using pcnt_unit_t = int;
struct pcnt_config_t {
    int pulse_gpio_num, ctrl_gpio_num, lctrl_mode, hctrl_mode, pos_mode, neg_mode;
    int counter_h_lim, counter_l_lim, unit, channel;
};

int pcnt_unit_config(const pcnt_config_t*);
int pcnt_counter_pause(pcnt_unit_t);
int pcnt_counter_resume(pcnt_unit_t);
int pcnt_set_filter_value(pcnt_unit_t, uint16_t);
int pcnt_filter_enable(pcnt_unit_t);
int pcnt_counter_clear(pcnt_unit_t);
int pcnt_get_counter_value(pcnt_unit_t, int16_t*);
