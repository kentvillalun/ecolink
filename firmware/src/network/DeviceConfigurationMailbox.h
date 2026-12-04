#pragma once

#include "DeviceApiResponse.h"
#include <atomic>

namespace DeviceApi {
// A single latest-value slot. Neither task waits if the other owns the slot.
class ConfigurationMailbox {
public:
    bool offer(const Configuration& value) {
        if (locked_.test_and_set(std::memory_order_acquire)) return false;
        value_ = value;
        ready_ = true;
        locked_.clear(std::memory_order_release);
        return true;
    }

    bool take(Configuration& value) {
        if (locked_.test_and_set(std::memory_order_acquire)) return false;
        const bool ready = ready_;
        if (ready) {
            value = value_;
            ready_ = false;
        }
        locked_.clear(std::memory_order_release);
        return ready;
    }

private:
    std::atomic_flag locked_ = ATOMIC_FLAG_INIT;
    Configuration value_{};
    bool ready_ = false;
};

inline ConfigurationMailbox& configurationMailbox() {
    static ConfigurationMailbox mailbox;
    return mailbox;
}
}
