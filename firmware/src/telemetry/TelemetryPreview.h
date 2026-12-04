#pragma once

class Print;
struct SensorSnapshot;

void writeTelemetryJson(Print& output, const SensorSnapshot& snapshot);
void printTelemetryPreview(Print& output, const SensorSnapshot& snapshot);
