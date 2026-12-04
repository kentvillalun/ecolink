#pragma once

#include <stdint.h>
#include <string>

constexpr int INPUT = 0;
constexpr int ADC_11db = 3;

void pinMode(uint8_t pin, int mode);
void analogSetPinAttenuation(uint8_t pin, int attenuation);
int analogRead(uint8_t pin);

class Print {
public:
    std::string output;

    void print(char value) { output += value; }
    void print(const char* value) { output += value; }
    void println(const char* value = "") { output.append(value).append("\r\n"); }
    void printf(const char* format, ...);
};

template <typename T>
T constrain(T value, T low, T high) {
    return value < low ? low : value > high ? high : value;
}
