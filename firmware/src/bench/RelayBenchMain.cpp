#include "PumpSimulationBuild.h"

#ifdef ECOLINK_RELAY_TEST
#include <Arduino.h>
#include "RelayBenchTest.h"

namespace {
RelayBenchTest relayTest;
}

void setup() {
    relayTest.begin();
    Serial.begin(115200);
    relayTest.announceStartup();
}

void loop() {
    relayTest.poll();
}
#endif
