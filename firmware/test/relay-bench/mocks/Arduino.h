#pragma once

#include <stddef.h>
#include <stdint.h>
#include <string>

struct MockRelaySerial {
    std::string input;
    std::string output;
    int writeSpace = 127;
    unsigned reads = 0;
    void begin(unsigned long baud);
    int available() const;
    int availableForWrite() const;
    int read();
    size_t write(const uint8_t* buffer, size_t length);
};

extern MockRelaySerial Serial;
uint32_t millis();
