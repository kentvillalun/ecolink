# EcoLink firmware

The firmware reads a capacitive analog soil moisture sensor on ADC1 GPIO 34,
a DHT22 on GPIO 27, and YF-S201 water-flow pulses on GPIO 26. It reports
readings locally and emits a five-second heartbeat. The optional HTTP
publisher sends `soilRaw`, `soilMoisturePercent`, `temperatureC`, `humidityPercent`,
and `flowRateLpm`. The API's `litres` is per watering event. The displayed
volume is cumulative since boot.
The `esp32dev` target is for classic ESP32 simulation. The physical board model
and pinout are pending confirmation.

The firmware averages eight accepted 12-bit samples taken 250 ms apart. The averaged
raw value is rounded to an integer. The soil calibration profiles are defined
in `include/BoardConfig.h`.

| Build profile | Dry ADC | Wet ADC | Serial calibration label |
| --- | ---: | ---: | --- |
| `esp32dev-physical` | 3300 | 1000 | `measured-physical` |
| `esp32dev`, `esp32dev-pump-sim`, `esp32dev-auto-sim` | 3000 | 1200 | `provisional-simulation` |

The EcoLink team measured the physical values for its capacitive soil sensor.
Recheck the endpoints if the sensor or measurement setup changes.
The percentage is `100 * (dry - raw) / (dry - wet)`, clamped to 0–100%.
Invalid calibration yields `moisture=null` while preserving the raw reading.

### Soil electrical validity and disconnection

Each sample must fall within the inclusive electrical range **100–4000**
configured in `include/BoardConfig.h`. These provisional guard bands reject
codes near both 12-bit rails and leave room beyond the measured dry and wet
references. Accepted readings beyond the calibration endpoints still clamp to
0% or 100%. Confirm the electrical limits against the connected and unplugged
reading distributions during bench testing.

A rejected sample immediately reports `valid=no`, discards any partial
average, and replaces the previous soil values with null in the telemetry
preview. Recovery requires eight consecutive accepted samples. A rejected
reading resets automatic start qualification and triggers the existing
`SENSOR_FAULT` shutdown during a simulated automatic or manual run. Fresh
readings allow an explicit fault clear. A separate `arm` is required before
watering can resume.

GPIO 34 is an ADC1 input without an internal pull-up or pull-down. An
unplugged input can float into the accepted range, so range checking alone
can miss a disconnection. A pull-down on the ESP32 side of the connector
can bias an open signal toward ground. [Espressif ESP32 GPIO guide](https://docs.espressif.com/projects/esp-idf/en/v4.4.7/esp32/api-reference/peripherals/gpio.html)

For later bench verification, keep the pump disconnected. Record the dry,
wet, and intermediate raw readings before fitting a resistor. With power off,
fit a pull-down between GPIO 34 and ground on the controller side of the
connector. Choose a resistance large relative to the sensor's output
impedance. For a resistive output model, about 100 times the output impedance
keeps divider loss below 1%. A 100 kΩ resistor is a starting candidate if the
output impedance is about 1 kΩ or lower. Confirm that it pulls the unplugged
input consistently below ADC 100, including after reboot, and that connected
readings and noise remain within the calibration tolerance. Repeat unplug and
replug checks. If the connected readings shift or the unplugged input stays
in range, reassess the resistance and signal conditioning before use.

The host regression checks both calibration profiles, per-sample rejection,
recovery, and null telemetry. Run `python -B test/soil/run.py` from `firmware/`.

The DHT22 interval defaults to 2500 ms and is configurable in
`include/BoardConfig.h`, with a 2000 ms minimum. Each attempt reads a single
frame for both fields. Temperature is valid from -40 to 80 °C and relative
humidity from 0 to 100%. Non-finite or out-of-range fields print as `null`.
The module timestamps each attempt at completion for freshness checks.

The polling schedule uses `millis()`. Adafruit's DHT transaction itself is
synchronous. It includes a 1 ms delay, a 1100 µs start pulse, and timing-critical
pulse reads with timeouts. Soil sampling and the heartbeat can be delayed
briefly while that transaction runs.

## Wi-Fi station

The Wi-Fi manager starts an asynchronous association attempt, then polls for
an assigned IP address from the main loop. By default it cancels an attempt
after 15 seconds and waits 5 seconds before retrying. The same wait follows
connection loss. Configure both intervals in `include/WifiConfig.h`.
The manager enforces a retry delay of at least one second. Serial reports
state transitions and the IP address and RSSI when connected.

Sensor acquisition, heartbeat, and the preview continue during association
and retry waits. SDK calls and the existing synchronous DHT22 read may
introduce brief loop delays. The ESP32 core can make one internal retry after
the first station failure. The firmware manages the subsequent retry schedule.
The serial preview remains available regardless of transmission status.

The default `esp32dev` environment uses the open `Wokwi-GUEST` network on
channel 6. To configure a physical ESP32 build, copy
`include/WifiCredentials.example.h` to `include/WifiCredentials.local.h`
and edit the placeholders **in the local file**. Git ignores the local file.
Build with `pio run -e esp32dev-physical`. Use a 2.4 GHz access point for
the classic ESP32. The default build and the checked-in Wokwi configuration
use `esp32dev`, with pump actuation and HTTP telemetry transmission disabled.
The physical firmware image contains the configured Wi-Fi credentials, so
keep the image private. The manager disables SDK persistence before station
initialization and omits credentials from serial output.

## Combined sensor snapshot

Each acquisition module runs on its own schedule and records completed
readings in `SensorSnapshotStore`. Snapshot generation copies the latest
values and applies freshness limits while acquisition retains its pulse
counter, cumulative volume, and timers.

The firmware prints a snapshot at startup and every 10 seconds thereafter.
The snapshot timestamp and each field's sample timestamp are local
`millis()` values. Ages use unsigned subtraction across clock rollover.
Adjust the reporting interval and freshness limits in `include/BoardConfig.h`.

| Fields | Fresh while age is below |
| --- | ---: |
| Soil raw and moisture percentage | 5000 ms |
| DHT22 temperature and humidity | 6000 ms |
| Flow rate and cumulative volume | 3000 ms |

- **Unavailable:** The first reading is pending.
- **Invalid:** The most recent result failed validation. A previous valid
  value is discarded for that field. For example, invalid soil calibration
  can leave the raw reading valid while the percentage is invalid.
- **Stale:** The latest valid result has reached its freshness limit.
- **Valid:** The latest result passed validation and is within its freshness
  limit. Zero flow is a valid numeric value when no pulses are detected in
  a valid interval.

Each snapshot prints field status, sample time, and age, then a line of JSON
prefaced by `Telemetry preview:`. Unavailable, invalid, and stale values are
all `null` in the JSON. The startup preview is:

```json
{"soilRaw":null,"soilMoisturePercent":null,"temperatureC":null,"humidityPercent":null,"flowRateLpm":null,"pumpState":"IDLE","pumpSource":null}
```

The serial and HTTP payloads share one JSON writer. The cumulative
volume is printed separately as `Local totalLitres`. Samples are taken at
different times, so use the timestamps when comparing fields. The synchronous
DHT22 transaction and serial printing can add small delays to reports.

## Phase 4B API transmission

**Verification status:** The PlatformIO build, host regressions, and isolated
loopback stub checks passed. Live HTTPS and end-to-end integration with an
isolated EcoLink backend and test database remain pending.

The default build keeps transmission disabled. For an authorized test, copy
`include/TelemetryCredentials.example.h` to the Git-ignored
`include/TelemetryCredentials.local.h`, populate the test settings, set
`enabled = true`, and build with the process-scoped flag
`PLATFORMIO_BUILD_FLAGS=-D ECOLINK_ENABLE_TELEMETRY`. The host and port refer
to a test server. The path is fixed to `POST /device/readings`. Keep the
local header and enabled images private. The latter embed the device key.

HTTPS requires the authorized server's PEM trust anchor, a matching DNS
hostname, and a configured test NTP server. The worker waits for a usable UTC
clock. The Arduino TLS client verifies the chain and hostname. The firmware
also checks the peer and CA dates before sending the request because ESP32
Arduino's pinned SDK build omits automatic certificate date checks. Keep
plain HTTP for isolated tests and use only a disposable fixture key there.

Periodic snapshots feed a one-entry queue for a separate FreeRTOS worker.
The startup preview stays local. The worker skips samples that have been
queued for a second, and skips scheduled sends while offline or backing off.
There is no backlog or replay. TCP connect uses a 5-second timeout, TLS
handshake uses an 8-second timeout, and the response loop has an 8-second
deadline. DNS and socket writes also use the ESP32 SDK's own timeouts.

HTTP 200 requires a complete device response that passes Phase 7B validation.
HTTP 401 or 403 pauses telemetry until restart.
HTTP 429 honors numeric `Retry-After` in the 10–300 second range and otherwise
waits 60 seconds. Network errors, TLS failures, malformed responses, and 5xx
responses wait at least 20 seconds. Other unexpected statuses wait 60
seconds. Redirects are rejected. The next eligible ten-second snapshot
provides fresh measurements for a retry.

## Phase 7B device response validation

The network worker validates the HTTP 200 response before reporting it as
accepted. The top-level object requires status `success`, all seven `config`
fields, and `command` as either null or an object with `id`, `durationSeconds`
and `expiresAt`. The parser uses fixed-size storage, caps the JSON body at
1536 bytes, and rejects duplicate or unknown keys, unexpected nesting, and
out-of-range values.

Thresholds are integers in 0–100 with start strictly below stop. Runtime
must be positive. Cooldown can be zero. Both are capped at 2,147,483 seconds
for safe conversion to milliseconds within the signed 32-bit timing range.
Calibration fields must be present even when null. Soil endpoints use the
12-bit ADC range, and a complete pair must have dry above wet. A partial
pair remains identifiable and is insufficient to replace local calibration.
Flow calibration, when supplied, must be a finite positive number.

Manual commands need a non-nil UUID, a positive duration within the returned
runtime limit, and a calendar-valid UTC timestamp ending in Z. The worker
distinguishes expired commands and commands whose expiry cannot be checked
against a trusted clock. A structurally valid response can still report
accepted in either case. The worker discards all commands after validation.

Run `python -B test/device-api/run.py` from `firmware/` to exercise the
response validation and confirm its isolation from local irrigation.

## Phase 7C irrigation configuration simulation

The telemetry worker offers the parsed configuration through a one-slot,
thread-safe mailbox. A newer offer can replace an unread value. Neither task
waits for the other, and a contended offer can be dropped. The regular
telemetry schedule can deliver the settings again. Only the dedicated
`esp32dev-config-sim` environment consumes this mailbox. Its producer is
a local mock of the backend response and the build rejects HTTP and
physical pump flags.

The configuration manager starts with the simulation board defaults. It
validates each complete candidate before staging it and applies all effective
settings together from the main loop, only when the pump is idle. A valid
latest response supersedes an older pending response. Invalid updates leave
active and pending settings intact. Identical effective settings leave the
qualification count intact. A change resets qualification, and activation
still needs three new fresh, valid readings strictly below the start
threshold. A zero start threshold disables automatic starts. The stop
threshold is inclusive. Applying settings preserves the local arm and fault
rules. A fault must be cleared explicitly before a pending change can apply.

| Setting | Simulation application rule |
| --- | --- |
| Moisture thresholds | Integers in 0–100, with start strictly below stop. |
| Runtime | Reject values of 4 seconds or less so the existing priming grace can expire before the runtime limit. Cap accepted values at the existing 15-second hard limit. |
| Cooldown | Use at least the existing 8-second minimum. Longer backend durations are supported up to the parser's conversion limit. Existing local manual arbitration still applies. |
| Soil calibration | Both endpoints must be supplied together and lie within 100–4000 ADC counts, with dry at least 400 counts above wet. At that minimum span one ADC count represents at most 0.25 percentage points. Both null selects the local 3000/1200 simulation profile. |
| Flow calibration | Null selects 450 pulses/L. The provisional simulation range is 225–650 pulses/L. The lower bound is half nominal. At the upper bound and 30 L/min, 100 seconds produces 32,500 pulses, within the existing PCNT single-wrap assumption. |

Active settings stay fixed during a run and its cooldown. Applying new soil
calibration drops the partial ADC average and cached soil readings, then
requires a full eight-sample window. Changing flow calibration starts a new
window and cumulative volume from the current PCNT count. Cached readings
under the old calibration are withdrawn from pump input and telemetry.
All settings are volatile. The physical profile remains 3300/1000 and the
physical telemetry image has no configuration consumer or pump output.

Run `python -B test/config/run.py` from `firmware/` for the host suite. To
try the isolated Wokwi fixture, build `esp32dev-config-sim` and temporarily
point both Wokwi artifact paths at `.pio/build/esp32dev-config-sim/`. The
tracked Wokwi configuration selects the safe default image.

1. Start Wokwi and enter `config status` through the interactive serial
   connection described below. Verify the default settings and the disarmed
   pump. Enter `config demo` and check for the applied 40/65 thresholds,
   12-second runtime, 10-second cooldown, 3200/1300 soil calibration, and
   500 pulses/L. The LED stays off. The fixture includes a manual command,
   which the firmware discards.
2. Provide flow pulses, enter `arm`, and hold soil below 40%. Check that
   three qualifying readings are required and that a healthy run stops at
   65% or above. Repeat `config demo` while qualifying to check that the
   repeated settings leave the count intact.
3. Enter `config defaults` during a run or cooldown and verify that the
   response stays pending until idle. Use `config status` to check the
   active values and pending flag. Restore the Wokwi paths to `esp32dev`
   afterward.

## Phase 7D pump state telemetry

In pump simulations, the ESP32 snapshots the controller's state and source
together after that loop's safety and control processing. The JSON remains
the same seven fields. `RUNNING` carries `AUTO` or `MANUAL`; `IDLE`,
`COOLDOWN`, and `FAULT` carry null. These are controller states. The GPIO 25
LED remains the simulation output, and the physical builds report
`IDLE` with a null source. All pump simulation environments prohibit HTTP.

The boot preview is local. The ten-second preview schedule continues
independently of state changes. Each loop can report at most one new state
and source pair. A change between periodic previews produces a compact
`Pump transition preview:` with the current JSON. If a periodic preview is
due at the same time, its JSON serves both purposes. Arming by itself leaves
the reported state unchanged.

The telemetry worker keeps one pending snapshot and sends from its own task.
A newer snapshot replaces the pending one. A pump transition also invalidates
any older snapshot the worker already dequeued but has yet to dispatch. The
transport checks that revision again after TCP/TLS setup, immediately before
the first HTTP write. Supersession before that point causes no new retry
delay. Requests that pass that check are in flight and may reach the server
after a local state change. A timed-out request may still be processed
server-side. The existing API has no sequence field to enforce ordering
at the database.

While disconnected, backing off, or waiting for a valid HTTPS clock, the
worker drops ineligible snapshots. It also drops snapshots that have spent
at least a second in its input queue. The next eligible fresh snapshot
reports the latest state. Sensor acquisition, safety checks, and the
heartbeat run independently. Configuration handoff and remote command
discarding continue as in Phase 7C.

Run `python -B test/pump-telemetry/run.py` from `firmware/` for the host
tests. For Wokwi, temporarily select one of the existing pump simulation
images and run the [pump checks](test/phase-6-verification.md#manual-wokwi-retest).
Watch for `RUNNING` with the matching source, `COOLDOWN` after a normal stop,
`FAULT` on a safety shutdown, and `IDLE` after recovery. Restore both Wokwi
paths to the default `esp32dev` image afterward.

## Phase 8C physical telemetry

`esp32dev-physical-telemetry` uses the physical Wi-Fi and sensor profile,
including the measured soil calibration and electrical validity range. It
publishes the same seven-field `POST /device/readings` payload every ten
seconds. Invalid soil readings send `null` for both `soilRaw` and
`soilMoisturePercent`. `pumpState` stays `IDLE` and `pumpSource` stays `null`.
Physical pump control remains disabled. The worker can hand off parsed
configuration, with application limited to the dedicated simulation
environment. Returned commands are discarded.

Prepare the ignored local headers from `firmware/` in PowerShell. The
commands preserve existing local files.

```powershell
if (-not (Test-Path -LiteralPath 'include/WifiCredentials.local.h')) {
    Copy-Item -LiteralPath 'include/WifiCredentials.example.h' -Destination 'include/WifiCredentials.local.h'
}
if (-not (Test-Path -LiteralPath 'include/TelemetryCredentials.local.h')) {
    Copy-Item -LiteralPath 'include/TelemetryCredentials.example.h' -Destination 'include/TelemetryCredentials.local.h'
}
git check-ignore -- include/WifiCredentials.local.h include/TelemetryCredentials.local.h
```

In `WifiCredentials.local.h`, fill in `ssid` and `password` for the approved
2.4 GHz network. In `TelemetryCredentials.local.h`, set these fields for the
authorized endpoint before enabling the publisher.

| Field | Required setting |
| --- | --- |
| `host` | The backend's DNS hostname, with no scheme, port, or path. It must match the TLS certificate hostname. |
| `port` | `443` for the standard HTTPS endpoint. |
| `deviceKey` | The device key provided by the project owner. Enter it only in the ignored local header. |
| `trustedCaPem` | The authorized server's trusted CA certificate in PEM format, including its BEGIN and END lines. A C++ raw string such as `R"PEM(...)PEM"` preserves the PEM line breaks. |
| `ntpServer` | The DNS hostname of an approved time server reachable from the device network. |
| `https` | `true`. |
| `allowPlainHttpForTest` | `false`. The physical build rejects plain HTTP and this test override. |
| `enabled` | `false` in the template. Set to `true` only for an authorized test after filling the endpoint, key, CA certificate, and time server. |

Keep the local headers and compiled telemetry image private. The image embeds
the Wi-Fi and device credentials. Certificate and hostname validation remain
enabled. The worker waits for UTC and checks certificate dates before sending
the key. The HTTPS path does not redirect or fall back to plain HTTP.

Compile from `firmware/` using PowerShell. Once physical upload and backend
testing are approved, use `device list` to identify the ESP32's port and
replace `COM7` if needed. Close the monitor before uploading.

```powershell
$pio = "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe"
& $pio run -e esp32dev-physical-telemetry
& $pio device list
$port = 'COM7'
& $pio run -e esp32dev-physical-telemetry -t upload --upload-port $port
& $pio device monitor --port $port --baud 115200
```

Expected success lines after Wi-Fi association, valid UTC, and HTTP 200:

```text
Telemetry transmission enabled for configured endpoint.
Pump control disabled.
Telemetry accepted (HTTP 200, minimum retry ms=0).
```

| Serial indication | Check |
| --- | --- |
| `Telemetry transmission disabled.` | Confirm the intended environment and the local `enabled` setting. |
| `Telemetry configuration invalid. Transmission disabled.` | Check the hostname, port, populated key, CA and time server, and both HTTPS flags. |
| `Wi-Fi disconnected. Retry scheduled.` | Check the approved 2.4 GHz network and local Wi-Fi settings. Sensor collection and the heartbeat continue while reconnecting. |
| `Telemetry waiting for UTC time for HTTPS.` | Check reachability of the configured time source. |
| `Telemetry TLS connection or certificate validation failed` | Check UTC, hostname, certificate dates, and trusted CA. Keep verification enabled. |
| `Telemetry authentication rejected` | HTTP 401 or 403 pauses requests until restart. Check the approved key privately, then rebuild and restart. |
| `Telemetry rate limited` | HTTP 429 waits for the bounded retry period printed in the log. |
| `Telemetry network error or timeout`, `Telemetry malformed response`, or `Telemetry server error` | Check network reachability or the authorized server response. The worker waits at least 20 seconds and retries with fresh measurements. |
| `Telemetry HTTP response rejected` | Check endpoint and server configuration. Redirects are rejected. |

Phase 8C verification uses host mocks, an isolated loopback stub, and a build
with disposable placeholders. Physical upload, live HTTPS, and deployed
backend testing remain pending.

## Water flow

The ESP32 pulse counter (PCNT unit 0) counts rising edges in hardware, including
during DHT22 reads. The firmware snapshots the running counter without
pausing it and accounts for a hardware wrap between snapshots. It normally
takes snapshots at least once per second, even with a longer report interval.
If a gap reaches 100 seconds or a snapshot fails, the firmware invalidates the
affected window and the cumulative volume. Instantaneous flow can recover
after a complete window. The cumulative volume restarts at boot.

The default reporting interval is 1000 ms and the provisional calibration is
450 pulses/L. Both are configurable in `include/BoardConfig.h`. The actual
elapsed time drives the calculation:

- Flow (L/min) = interval pulses × 60,000 / (pulses/L × elapsed milliseconds).
- Total volume (L) = cumulative pulses / pulses/L.

Zero pulses is a valid result with a working counter and valid calibration.
It indicates that no edges were detected. A disconnected or failed sensor can
also produce zero pulses. The sensor is rated for 1–30 L/min, and readings
below 1 L/min may be unreliable. Calibrate it against a measured volume.

The GPIO 26 circuit in Wokwi is a digital signal model. Verify the actual
YF-S201 supply requirements, output circuit, and signal voltage before wiring.
ESP32 GPIOs are 3.3 V inputs and are not 5 V tolerant. Use a signal interface
appropriate for the verified output.

### Future pump flow checks

Allow a bounded startup and priming period, then verify flow after activation.
Detect sustained no-flow and unexpected flow loss during irrigation. Shut down
the pump locally on a flow fault, report `FAULT` once telemetry is available,
and prevent uncontrolled automatic restart. No-flow can result from an empty
tank, blocked pipe, defective pump, airlock, or sensor failure.

## Phase 5A pump simulation

**Verification status:** The user completed all 12 manual Wokwi checks and
reported 12 passes. The automated host regressions passed separately.
See the [Phase 5A verification record](test/phase-5a-verification.md).

The shared controller starts disarmed in `IDLE`. A healthy, armed local start
enters `RUNNING` with exactly one source. Manual duration expiry with proven
flow or `stop` enters `COOLDOWN`. A runtime limit, invalid or stale control
input, no flow, or output write failure enters a latched `FAULT` with output
off requested. All inactive states have a null source. Clearing a fault with
fresh inputs returns to disarmed `IDLE`. A reboot discards the run and arm state.

GPIO 25 drives the active-high virtual LED through a 220 Ω resistor. The
output adapter supports both polarities and preloads the inactive level before
enabling output. The simulation build flag is rejected with the physical
profile or the API telemetry opt-in flag. The regular build leaves pump
control disabled and reports `IDLE` with a null source. Simulation commands
produce a separate `Pump sim` serial line, and Phase 7D also reflects the
simulated state in the JSON preview.

The **four-second priming grace** and **two consecutive zero-pulse windows**
are provisional Wokwi settings. A complete post-start window with pulses must
arrive before the end of priming. A manual run that ends before flow is proven
reports `NO_FLOW`. After priming, only distinct, contiguous windows count
toward the consecutive-zero rule. A valid zero-flow window can still qualify
as a healthy input while idle. Soil and flow must remain valid and fresh.
The DHT22 stays diagnostic.

The simulation has a 15-second continuous runtime cap and an eight-second
cooldown. A manual start can bypass cooldown when fresh inputs pass both
interlocks. Requests beyond the runtime cap still shut down at the cap and
report `RUNTIME_LIMIT`. A manual run that reaches its requested duration
without tripping any safety check reports `MANUAL_COMPLETE`. At an exact tie
with the cap, a healthy manual run can complete normally. An update after
the cap reports a runtime fault.

### Build and verify the simulation

From `firmware/` in PowerShell, build the opt-in Wokwi image:

```powershell
$pio = "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe"
& $pio run -e esp32dev-pump-sim
```

For the Phase 5A checks, temporarily set both paths in `wokwi.toml` to the
`firmware.bin` and `firmware.elf` under `.pio/build/esp32dev-pump-sim/`.
Open `firmware/` in VS Code, run **Wokwi: Start Simulator**, and use the
serial input at 115200 baud. Send one command per line using Enter. The
commands are `status`, `arm`, `manual <seconds>`, `auto`, `stop`, and
`clear`. The `auto` command injects an AUTO request for controller testing.
The potentiometer supplies a sensor reading only. The VS Code Wokwi Terminal
may show no local echo while you type. Press Enter and look for the response.

1. Confirm the LED is dark and startup says `Pump simulation ready on GPIO 25.
   Disarmed.` and `Telemetry transmission disabled.` Wait for a soil and flow
   reading. Send `auto` and confirm it is rejected while disarmed.
2. Leave the flow switch left so pulses reach GPIO 26. Send `arm`, then
   `manual 6`. Confirm the LED lights and serial reports `RUNNING` with source
   `MANUAL`. While it is on, send `auto` and confirm it is rejected as already
   running. After six seconds, expect the LED to go off and
   `COOLDOWN` with `MANUAL_COMPLETE`. While in cooldown, `auto` is rejected
   but another valid `manual 6` can start. Send `stop` to end that run.
3. After cooldown, slide the flow switch right and wait for a zero-pulse
   report. Send `auto`. Expect `FAULT` with `NO_FLOW` at about four simulated
   seconds. Restore pulses and confirm the LED remains dark. Send `clear`
   and confirm the output is still off and disarmed.
4. Send `arm`, then `auto` with pulses present. Let a complete post-start
   window pass, then turn pulses off. The LED should go dark after two
   complete consecutive zero-pulse windows, with a `NO_FLOW` fault.
5. Restore pulses, wait for a fresh report, then send `clear`, `arm`, and
   `auto`. Leave pulses on and confirm `RUNTIME_LIMIT` around 15 simulated
   seconds. Also restart Wokwi during a run and confirm there is no restart
   of watering. Throughout, check the heartbeat, sensors, and API preview.

When finished, return both Wokwi paths to `.pio/build/esp32dev/`.
The host tests require g++ and can be run
from `firmware/` with:

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\python.exe" test/pump/run.py
```

The LED test verifies commanded output. Before physical actuation, verify relay
polarity, ESP32 input and output levels, and compatibility with the driver and
load. Tank level is unmeasured, so the controller cannot confirm water is
available before a start. Calibrate actual flow against a measured volume and
measure priming duration in the intended plumbing. Validate an independent
hardware fail-safe that keeps the pump off during boot, reset, brownout,
power recovery, and a stalled firmware loop.

## Phase 6 autonomous irrigation simulation

The user reported **14 of 14 Phase 6D manual Wokwi scenarios passed**. Phase 6E
reran the host and loopback regressions, built all three firmware environments,
and restored the default Wokwi image. The [Phase 6 verification record](test/phase-6-verification.md)
records the user-reported results separately from the automated evidence.

The autonomous image waits for `arm`, then starts after three consecutive,
distinct soil reports strictly below 30%, each still under five seconds old.
The interval between averaged readings is about two seconds. After a start,
the pump continues through the 30–60% band and shuts off on the first valid
report at or above 60%. If flow is proven, serial reports `TARGET_REACHED`
and the controller starts its eight-second cooldown.

Safety checks precede target completion. Invalid or stale soil or flow stops
the pump immediately. Flow must be proven even if the target is reached
during the four-second priming grace. The 15-second hard limit and two
consecutive complete zero-pulse windows still apply. A healthy manual
request processed before the automatic start gets priority. `stop` inhibits
automatic starts until `arm`, and `clear` leaves the controller disarmed.
The `auto` command reports the automatic policy's status in this build.

Phase 6 uses a strict start boundary and immediate shutdown on invalid or
stale control readings. The [current API guide](../docs/device-api.md#pump-behavior)
describes an inclusive start boundary and waiting for about three bad soil
readings. The autonomous simulation uses local settings. HTTP transmission
stays disabled, and the current JSON preview shows the simulated controller
state and source.

To repeat the simulation, build `esp32dev-auto-sim` from `firmware/` and
temporarily select that environment's BIN and ELF in `wokwi.toml`. The
[manual Wokwi procedure](test/phase-6-verification.md#manual-wokwi-retest)
includes the steps to restore the default image afterward.

The Wokwi soil calibration, flow calibration, and priming limits remain
provisional. The current hardware scope provides no tank-level protection.
Physical relay polarity, electrical compatibility, and independent shutdown
through reset, brownout, and a stalled firmware loop still require bench
validation.

## Build

Open this `firmware/` folder in VS Code. In the PlatformIO terminal, run:

```powershell
pio run -e esp32dev
```

If `pio` is unavailable in PowerShell, use the standard Windows installation:

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" run -e esp32dev
```

The build produces `firmware.bin` and `firmware.elf` under `.pio/build/esp32dev/`.
PlatformIO installs the pinned Adafruit DHT sensor library 1.4.6 and
Adafruit Unified Sensor 1.1.15.

## Simulate

1. The default `wokwi.toml` points to `firmware.bin` and `firmware.elf` in
   `.pio/build/esp32dev/`. In the VS Code Command Palette, run
   **Wokwi: Start Simulator**. If the
   extension asks for activation, run **Wokwi: Request a new License**.
   Select **Open**, then **GET YOUR LICENSE** in the browser. Sign in if
   prompted and approve the handoff to VS Code. Once VS Code confirms
   activation, run **Wokwi: Start Simulator** again.
2. Observe the simulated serial output at 115200 baud:

   ```text
   EcoLink firmware initializing.
   Development phase: 6B.
   ESP32 initialization successful.
   Soil moisture acquisition enabled (GPIO 34).
   DHT22 acquisition enabled (GPIO 27).
   Water flow acquisition enabled (GPIO 26).
   Wi-Fi station mode configured.
   Telemetry transmission disabled.
   Pump control disabled.
   EcoLink startup complete.
   ```

3. Look for `Wi-Fi connecting.`, then `Wi-Fi connected. IP=...` with
   the DHCP address and RSSI. The exact address depends on the simulator
   gateway. The default Wokwi access point is sufficient for this check.
4. Check that `EcoLink heartbeat.` first appears after five seconds of
   simulated time and repeats every five seconds. Stop and restart the
   simulator to check that the startup sequence appears once per boot.
5. Turn the potentiometer and hold it steady for about four simulated seconds.
   Confirm the single `Soil moisture raw=...` line changes with the knob.
   The line reports the raw value, percentage, validity, and calibration status.
6. Use the printed raw value to check the conversion. Near 3000, expect about
   0%. Near 1200, expect about 100%. Near 2100, expect about 50%.
   Above 3000 or below 1200, accepted samples clamp to 0% or 100% respectively.
   At either ADC rail, expect `raw=null moisture=null valid=no`. Move the
   potentiometer back within the electrical range and wait for eight accepted
   samples to recover.
7. Click the virtual DHT22. Confirm the initial values of `24.0` °C and
   `40.0`% relative humidity. Move its temperature slider alone, then its
   humidity slider alone. Wait for the next 2500 ms report after each change
   and confirm that only the corresponding DHT22 value changes. Check that
   the soil readings and heartbeat continue.
8. With the simulated flow switch to the left, the default 75 Hz clock feeds
   GPIO 26. Expect about 75 pulses per second, 10 L/min, and an increase of
   about 0.167 L per second. Slide the switch right to ground GPIO 26. After a
   full measurement interval, expect zero pulses, 0 L/min, and a steady total.
   Slide left again and check that the rate and cumulative volume resume.
9. To change the pulse rate, stop the simulation, edit the `flowClock`
   `frequency` attribute in `diagram.json`, and start again. Try `"8"` for
   low flow (~1.07 L/min), `"75"` for normal flow (10 L/min), and `"225"`
   for high flow (30 L/min). Frequencies are in Hz. Allow for one-pulse
   quantization and use the printed elapsed time when comparing values.
10. For the combined check, confirm the boot JSON shows all five sensor fields
   as `null`. After the first 10-second report, change the soil knob, then
   each DHT22 slider separately, allowing a new snapshot after each change.
   Check that only the relevant fields respond. Leave the flow clock on while
   moving the DHT22 sliders and compare pulse counts against the printed
   elapsed milliseconds. Watch for the five-second heartbeat throughout.
11. Turn the flow switch off and wait for a full flow interval and the next
    snapshot. Confirm `flowRateLpm` is numeric zero and the local total stays
    steady. Restore the clock and verify both the rate and total resume.
    At both settings, verify the JSON contains exactly seven fields, with
    `pumpState` set to `IDLE` and `pumpSource` set to `null`.

The Wokwi circuit uses a virtual DHT22 wired to 3.3 V, ground, and GPIO 27, with
a 10 kΩ pull-up from data to 3.3 V. Confirm the actual module pinout and any
built-in pull-up before wiring the physical sensor.

Measure the soil sensor's dry and wet endpoints in the intended soil and
calibrate the YF-S201 against a known water volume in the actual plumbing.
The virtual potentiometer and clock exercise the firmware. Physical sensor
accuracy and electrical compatibility require hardware verification.

## Test transmission in Wokwi

1. From the `firmware/` folder, run the loopback fixture in PowerShell.
   It validates the seven fields and returns a synthetic command on success.

   ```powershell
   & "$env:USERPROFILE\.platformio\penv\Scripts\python.exe" test/telemetry_stub.py
   ```
2. Use Wokwi for VS Code with local gateway access. In the ignored local
   telemetry header, set `host = "host.wokwi.internal"`, `port = 8765`,
   `https = false`, `allowPlainHttpForTest = true`, `enabled = true`, and
   `deviceKey = "phase4b-local-test"`. These settings are for the fixture.
3. Confirm both `wokwi.toml` artifact paths point to `.pio/build/esp32dev/`.
   Build the opt-in telemetry image in PowerShell:

   ```powershell
   $env:PLATFORMIO_BUILD_FLAGS = '-D ECOLINK_ENABLE_TELEMETRY'
   try {
       & "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" run -e esp32dev
   } finally {
       Remove-Item Env:PLATFORMIO_BUILD_FLAGS
   }
   ```

4. Run **Wokwi: Start Simulator** and expect `Telemetry accepted (HTTP 200,`
   after the first timed snapshot. Confirm the pump fields, sensor reports,
   and heartbeat keep their original behavior.
5. Restart the fixture with `--scenario rate`, `--scenario server`,
   `--scenario malformed`, or `--scenario redirect` to exercise failures.
   Use an intentionally incorrect disposable key for HTTP 401 and restart
   the firmware after restoring it. Stop the stub to test network failures.
6. Build `esp32dev` again without the environment flag to restore the
   transmission-disabled default image. Leave both Wokwi paths under
   `.pio/build/esp32dev/`.
