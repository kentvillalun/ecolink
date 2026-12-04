# Phase 5A verification

## Manual Wokwi result

The user confirmed **12 of 12 manual tests passed**. This is the user's
aggregate result for the Phase 5A Wokwi run. Individual case timestamps and
serial captures were not provided. The manual run used the virtual GPIO 25
LED and simulated sensors.

## Automated verification

| Check | Result | Coverage |
| --- | --- | --- |
| Pump controller and simulation host tests | Pass | State transitions, arbitration, reset, polarity, timing rollover, freshness, distinct flow windows, fault recovery, and bounded serial input. |
| PCNT and flow host regression | Pass | Counter rollover, sample timing, calibrated volume, zero flow, overflow boundaries, and counter failures. |
| Default and opt-in combined host regressions | Pass | Soil, DHT22, and flow acquisition, Wi-Fi timeout and reconnection, heartbeat, serial CRLF, and idle API preview during a simulated manual run. |
| HTTP parser and transport host regression | Pass | Mock sockets, HTTP status handling, malformed and truncated responses, timeouts, and rejection before writing credentials on invalid TLS setup or dates. |
| Telemetry worker host regression | Pass | Queueing, time gating, stale and offline drops, retry delays, and authentication pause. |
| Isolated loopback stub | Pass | Request validation and expected success and failure responses. |
| PlatformIO builds | Pass | Default and explicit `ECOLINK_PUMP_SIM` builds for `esp32dev`. |
| Static Wokwi and image checks | Pass | Existing sensor wiring, GPIO 25 LED circuit, and default Wokwi image restored after checking the simulation image. |

The host checks use mocked hardware or sockets. The firmware pump suite is
reproducible with `test/pump/run.py` and host g++. The loopback fixture is
`test/telemetry_stub.py`. The existing network and integrated host regressions
were rerun with their test harnesses. All seven regression runs returned exit
code `0`. The pump suite also verified that incompatible physical and telemetry
build options are rejected. Live HTTPS and the isolated EcoLink backend
integration remain outside this checkpoint.

### Firmware builds

| `esp32dev` build | Exit code | RAM | Flash |
| --- | --- | --- | --- |
| Opt-in pump simulation | `0` | 43,992 B (13.4%) | 756,909 B (57.7%) |
| Default, restored for Wokwi | `0` | 43,840 B (13.4%) | 753,837 B (57.5%) |

Wokwi resolves both firmware paths to `.pio/build/esp32dev`. The restored
image reports `Pump control disabled.` and `Telemetry transmission disabled.`
The ELF contains no pump controller, pump output, simulation, or HTTP transport
symbols. The default configuration uses `Wokwi-GUEST` with an empty password.
The private Wi-Fi and telemetry headers are gated by build flags and excluded
from Git, as are both sets of build artifacts.

## Resolved implementation errors

- PlatformIO initially found an incomplete ignored Adafruit library cache.
  The cache was set aside and the existing pinned libraries were restored.
- The first HTTP regression was missing its ignored parser source fixtures.
  Restoring the pinned fixtures allowed the suite to pass.
- The first combined simulation harness declared `ESP_OK` in two mocks.
  Windows also locked a temporary header during cleanup. The corrected
  harness used a shared mock declaration and passed on rerun.

## Physical verification still required

| Limitation | Physical verification needed |
| --- | --- |
| Relay polarity | Measure the relay's active and inactive logic levels, including when the controller is unpowered. |
| Electrical compatibility | Confirm the physical GPIO pinout, voltage and current limits, driver input compatibility, and load protection. |
| Tank-level protection | The sensor set has no tank-level input. A lack of pulses cannot identify an empty tank, so dry-start protection remains incomplete. |
| Flow calibration | Measure pulses per litre against a known volume in the actual plumbing. Test the usable range, especially near the sensor's rated minimum. |
| Priming duration | Measure normal startup and priming under the intended operating conditions. Four seconds and two zero-pulse windows are provisional Wokwi settings. |
| Hardware fail-safe | Verify an independent means of holding the pump off through boot, reset, brownout, power recovery, and loss of firmware execution. Check for unintended activation during each transition. |
