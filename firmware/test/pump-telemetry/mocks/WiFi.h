#pragma once

constexpr int WL_CONNECTED = 3;

struct Connection {
    int status() const;
};

extern Connection WiFi;
