#include "ManualCommandEligibility.h"

namespace RemoteCommands {
namespace {
Eligibility ledgerUnavailable(Health health) {
    switch (health) {
        case Health::StorageFailure: return Eligibility::LedgerStorageFailure;
        case Health::Corrupt: return Eligibility::LedgerCorrupt;
        case Health::UnsupportedVersion: return Eligibility::LedgerVersionUnsupported;
        default: return Eligibility::LedgerNotReady;
    }
}

Eligibility controllerEligibility(PumpController::StartResult result) {
    switch (result) {
        case PumpController::StartResult::Started: return Eligibility::Eligible;
        case PumpController::StartResult::Disarmed: return Eligibility::ControllerDisarmed;
        case PumpController::StartResult::Busy: return Eligibility::ControllerBusy;
        case PumpController::StartResult::CoolingDown: return Eligibility::ControllerCoolingDown;
        case PumpController::StartResult::FaultLatched: return Eligibility::ControllerFaultLatched;
        case PumpController::StartResult::SensorUnavailable: return Eligibility::SensorUnavailable;
        case PumpController::StartResult::Invalid: return Eligibility::ControllerPolicyRejected;
    }
    return Eligibility::ControllerPolicyRejected;
}
}

Eligibility ManualCommandEligibility::evaluate(const DeviceApi::ParsedManualCommand& candidate,
                                               VerifiedCommandClock::Reading now,
                                               const PumpController& controller,
                                               const PumpController::Inputs& inputs) {
    const auto* command = candidate.get();
    if (!command) return Eligibility::InvalidCommand;

    TimeSample verified{};
    switch (clock_.sample(now, verified)) {
        case VerifiedCommandClock::Status::Unverified: return Eligibility::UnverifiedUtc;
        case VerifiedCommandClock::Status::Discontinuity: return Eligibility::ClockDiscontinuity;
        case VerifiedCommandClock::Status::Verified: break;
    }
    switch (ledger_.check(*command, verified)) {
        case Decision::Available: break;
        case Decision::InvalidCommand: return Eligibility::InvalidCommand;
        case Decision::Unavailable: return ledgerUnavailable(ledger_.health());
        case Decision::StorageFailure: return Eligibility::LedgerStorageFailure;
        case Decision::UnverifiedTime: return Eligibility::UnverifiedUtc;
        case Decision::ClockDiscontinuity: return Eligibility::ClockDiscontinuity;
        case Decision::Expired: return Eligibility::Expired;
        case Decision::Duplicate: return Eligibility::PreviouslyConsumed;
        case Decision::Full: return Eligibility::LedgerFull;
        case Decision::Recorded: return Eligibility::LedgerNotReady;
    }

    // The parser and ledger both bound seconds before this milliseconds conversion.
    const uint32_t durationMs = command->durationSeconds * 1000u;
    const auto result = controllerEligibility(
        controller.checkStart(PumpController::Source::Manual, durationMs, verified.monotonicMs, inputs));
    if (result != Eligibility::Eligible) return result;
    return durationMs <= controller.manualRuntimeLimitMs() ? Eligibility::Eligible
                                                            : Eligibility::DurationExceedsLimit;
}
}
