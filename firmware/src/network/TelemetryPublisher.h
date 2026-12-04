#pragma once

struct SensorSnapshot;

namespace TelemetryPublisher {
enum class Startup { Disabled, Ready, InvalidConfig, Unavailable };

Startup begin();
void submit(const SensorSnapshot& snapshot);
void report();
}
