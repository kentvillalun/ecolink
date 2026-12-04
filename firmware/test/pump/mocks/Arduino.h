#pragma once

#include <cstdint>
#include <string>

uint32_t millis();

struct MockSerial {
    std::string input;
    std::string output;
    int reads = 0;

    int available() const;
    int read();
    void println(const char* message);
    void printf(const char* format, ...);
};

extern MockSerial Serial;
