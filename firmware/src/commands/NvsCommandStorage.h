#pragma once

#include "RemoteCommandLedger.h"

namespace RemoteCommands {
// Uses a single blob in the dedicated command NVS partition. No erase path.
class NvsCommandStorage final : public Storage {
public:
    bool begin() override;
    ReadStatus read(LedgerImage& image) override;
    bool write(const LedgerImage& image) override;

private:
    bool ready_ = false;
};
}
