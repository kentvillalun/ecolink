#pragma once

struct SensorSnapshot;

namespace TelemetryPublisher {
enum class Startup { Disabled, Ready, InvalidConfig, Unavailable };

Startup begin();
// The firmware loop is the sole producer of complete, immutable snapshots.
void submit(const SensorSnapshot& snapshot);
void report();
}
