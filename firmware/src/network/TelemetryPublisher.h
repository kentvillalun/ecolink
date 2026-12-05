#pragma once

struct SensorSnapshot;
struct Watering;

namespace TelemetryPublisher {
enum class Startup { Disabled, Ready, InvalidConfig, Unavailable };

Startup begin();
// The firmware loop is the sole producer of complete, immutable snapshots.
void submit(const SensorSnapshot& snapshot);
#ifdef ECOLINK_FLOW_EVENTS
// Kept in RAM until the server accepts it.
void submitWatering(const Watering& watering);
#endif
void report();
}
