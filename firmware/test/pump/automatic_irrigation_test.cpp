#include <cassert>
#include <initializer_list>
#include <limits>

#include "irrigation/AutomaticIrrigation.h"

void testAutomaticIrrigation() {
    constexpr uint32_t start = UINT32_MAX - 3000;
    AutomaticIrrigation policy;
    assert(policy.inhibited());
    assert(policy.recordSoil(29.0f, true, start, start, true));
    assert(policy.qualifyingReadings(start) == 0);
    policy.arm();

    assert(policy.recordSoil(29.9f, true, start + 2000, start + 2000, true));
    assert(!policy.recordSoil(29.9f, true, start + 2000, start + 2001, true));
    assert(!policy.recordSoil(20.0f, true, start + 1000, start + 2001, true));
    assert(!policy.recordSoil(20.0f, true, start + 6000, start + 2001, true));
    assert(policy.qualifyingReadings(start + 2001) == 1);
    assert(policy.recordSoil(29.0f, true, start + 4000, start + 4000, true));
    assert(!policy.recordSoil(20.0f, true, start + 2000, start + 4000, true));
    assert(policy.qualifyingReadings(start + 4000) == 2);
    assert(!policy.takeStartRequest(start + 4000));
    assert(policy.recordSoil(30.0f, true, start + 6000, start + 6000, true));
    assert(policy.qualifyingReadings(start + 6000) == 0);

    for (uint32_t offset : {8000u, 10000u, 12000u}) {
        assert(policy.recordSoil(29.0f, true, start + offset, start + offset, true));
    }
    assert(policy.qualifyingReadings(start + 12999) == 3);
    assert(policy.qualifyingReadings(start + 13000) == 2);
    assert(!policy.takeStartRequest(start + 13000));
    assert(policy.qualifyingReadings(start + 16999) == 1);
    assert(policy.qualifyingReadings(start + 17000) == 0);
    assert(!policy.takeStartRequest(start + 17000));
    assert(policy.recordSoil(29.0f, true, start + 18000, start + 23000, true));
    assert(policy.qualifyingReadings(start + 23000) == 0);  // Stale on arrival.
    assert(policy.recordSoil(29.0f, true, start + 24000, start + 24000, true));
    assert(policy.recordSoil(29.0f, true, start + 29000, start + 29000, true));
    assert(policy.qualifyingReadings(start + 29000) == 1);  // Gap resets the streak without a tick.
    assert(policy.recordSoil(29.0f, true, start + 31000, start + 31000, true));
    assert(policy.recordSoil(29.0f, true, start + 33000, start + 33000, true));
    assert(policy.takeStartRequest(start + 33000));
    assert(!policy.takeStartRequest(start + 33000));

    uint32_t at = start + 35000;
    for (float invalid : {std::numeric_limits<float>::quiet_NaN(),
                          std::numeric_limits<float>::infinity(),
                          -std::numeric_limits<float>::infinity(), -0.01f, 100.01f}) {
        assert(policy.recordSoil(5.0f, true, at, at, true));
        assert(policy.qualifyingReadings(at) == 1);
        at += 2000;
        assert(policy.recordSoil(invalid, true, at, at, true));
        assert(!policy.soilValid() && policy.qualifyingReadings(at) == 0);
        assert(!policy.targetReached(at));
        at += 2000;
    }
    assert(policy.recordSoil(29.0f, true, at, at, true));
    assert(policy.recordSoil(60.0f, false, at + 1, at + 1, true));
    assert(!policy.soilValid() && !policy.targetReached(at + 1));
    assert(policy.qualifyingReadings(at + 1) == 0);
    assert(policy.recordSoil(59.99f, true, at + 2, at + 2, true));
    assert(!policy.targetReached(at + 2));
    assert(policy.recordSoil(60.0f, true, at + 3, at + 3, true));
    assert(policy.targetReached(at + 5002));
    assert(!policy.targetReached(at + 5003));
    policy.inhibit();
    assert(policy.recordSoil(0.0f, true, at + 6000, at + 6000, true));
    policy.arm();
    assert(!policy.takeStartRequest(at + 6000));
    assert(policy.recordSoil(29.0f, true, at + 8000, at + 8000, false));
    assert(policy.qualifyingReadings(at + 8000) == 0);

    assert(policy.recordSoil(29.0f, true, at + 9000, at + 9000, true));
    assert(policy.recordSoil(29.0f, true, at + 12000, at + 12000, true));
    assert(policy.recordSoil(29.0f, true, at + 15000, at + 15000, true));
    assert(!policy.takeStartRequest(at + 15000));
    assert(policy.recordSoil(29.0f, true, at + 16000, at + 16000, true));
    assert(policy.takeStartRequest(at + 16000));
}
