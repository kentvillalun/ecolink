#pragma once

#include <stdint.h>
#include <stddef.h>

class Print {
public:
    virtual ~Print() = default;
    virtual size_t write(uint8_t byte) = 0;
    void print(const char* text);
    void print(char byte);
    void println(const char* text = "");
    void printf(const char* format, ...);
};

extern Print& Serial;
uint32_t millis();
void configTime(int offset, int daylight, const char* host);
