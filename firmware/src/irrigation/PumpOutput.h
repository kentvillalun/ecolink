#pragma once

#include <stdint.h>

// Non-actuating profiles configure the relay control pin as floating input.
bool initializeInactivePumpPin();

class PumpOutput {
public:
    enum class Polarity { ActiveHigh, ActiveLow };

    PumpOutput(uint8_t pin, Polarity polarity);
    bool begin();
    bool apply(bool on);

private:
    uint32_t level(bool on) const;

    const uint8_t pin_;
    const Polarity polarity_;
    bool ready_ = false;
    bool on_ = false;
    bool levelKnown_ = false;
};
