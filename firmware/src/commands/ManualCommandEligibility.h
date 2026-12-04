#pragma once

#include "VerifiedCommandClock.h"
#include "irrigation/PumpController.h"

namespace RemoteCommands {
enum class Eligibility {
    Eligible, InvalidCommand, UnverifiedUtc, ClockDiscontinuity, Expired, PreviouslyConsumed,
    LedgerNotReady, LedgerStorageFailure, LedgerCorrupt, LedgerVersionUnsupported, LedgerFull,
    DurationExceedsLimit, ControllerDisarmed, ControllerBusy, ControllerCoolingDown,
    ControllerFaultLatched, SensorUnavailable, ControllerPolicyRejected
};

// Advisory only. Evaluate using current, coherently owned controller inputs and
// the ledger owner's in-memory state. This never initializes or writes storage.
class ManualCommandEligibility {
public:
    ManualCommandEligibility(Ledger& ledger, VerifiedCommandClock& clock) : ledger_(ledger), clock_(clock) {}
    Eligibility evaluate(const DeviceApi::ParsedManualCommand& candidate, VerifiedCommandClock::Reading now,
                         const PumpController& controller, const PumpController::Inputs& inputs);

private:
    Ledger& ledger_;
    VerifiedCommandClock& clock_;
};
}
