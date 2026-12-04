#pragma once

#include <atomic>
#include <cstring>
#include "network/DeviceApiResponse.h"

namespace RemoteCommands {
// One slot for parsed responses. The producer and consumer never wait on one another.
class CommandMailbox {
public:
    enum class Offer { Accepted, Replaced, Duplicate, Conflict, Cleared, Empty, Invalid, Busy };
    enum class Take { Candidate, Empty, Busy };

    Offer offer(const DeviceApi::ParsedManualCommand& parsed) {
        if (!parsed.fromValidResponse()) return Offer::Invalid;
        if (locked_.test_and_set(std::memory_order_acquire)) return Offer::Busy;
        const auto result = update(parsed);
        locked_.clear(std::memory_order_release);
        return result;
    }

    Take take(DeviceApi::ParsedManualCommand& out) {
        out = {};
        if (locked_.test_and_set(std::memory_order_acquire)) return Take::Busy;
        const bool ready = slot_.get() != nullptr;
        if (ready) out = slot_;
        slot_ = {};
        locked_.clear(std::memory_order_release);
        return ready ? Take::Candidate : Take::Empty;
    }

private:
    Offer update(const DeviceApi::ParsedManualCommand& parsed) {
        const auto* next = parsed.get();
        const auto* current = slot_.get();
        if (!next) {
            const auto result = current ? Offer::Cleared : Offer::Empty;
            slot_ = {};
            return result;
        }
        if (current && std::strcmp(current->id, next->id) == 0) {
            return current->expiresAtUnixMs == next->expiresAtUnixMs &&
                           current->durationSeconds == next->durationSeconds
                       ? Offer::Duplicate : Offer::Conflict;
        }
        const auto result = current ? Offer::Replaced : Offer::Accepted;
        slot_ = parsed;
        return result;
    }

    std::atomic_flag locked_ = ATOMIC_FLAG_INIT;
    DeviceApi::ParsedManualCommand slot_;
};
}
