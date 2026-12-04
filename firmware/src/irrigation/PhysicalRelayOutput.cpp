#include "PhysicalRelayOutput.h"
#include "PumpSimulationBuild.h"

#ifdef ECOLINK_RELAY_TEST
#include <driver/gpio.h>

#include "BoardConfig.h"
#include "PumpOutput.h"

namespace {
constexpr auto relayPin = static_cast<gpio_num_t>(BoardConfig::pumpControlPin);
}

bool PhysicalRelayOutput::begin() {
    return release();
}

bool PhysicalRelayOutput::activate() {
    if (drive_ == Drive::OutputLow) return true;
    if (drive_ != Drive::Input) return false;
    // With the pad still released, preload LOW before enabling the output.
    if (gpio_set_level(relayPin, 0) == ESP_OK &&
        gpio_set_direction(relayPin, GPIO_MODE_OUTPUT) == ESP_OK) {
        drive_ = Drive::OutputLow;
        return true;
    }
    release();
    return false;
}

bool PhysicalRelayOutput::release() {
    if (initializeInactivePumpPin()) {
        drive_ = Drive::Input;
        return true;
    }
    // Try to disable the driver even if the complete no-pull setup failed.
    gpio_set_direction(relayPin, GPIO_MODE_INPUT);
    drive_ = Drive::Unknown;
    return false;
}
#endif
