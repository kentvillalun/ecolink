# EcoLink firmware

The firmware reads a capacitive analog soil moisture sensor on ADC1 GPIO 34,
a DHT22 on GPIO 27, and YF-S201 water-flow pulses on GPIO 26. It reports
readings locally and emits a five-second heartbeat. The optional HTTP
publisher sends `soilRaw`, `soilMoisturePercent`, `temperatureC`, `humidityPercent`,
and `flowRateLpm`. The API's `litres` is per watering event. The displayed
volume is cumulative since boot.
The `esp32dev` target is for classic ESP32 simulation. The physical board model
and pinout are pending confirmation.

The firmware averages eight 12-bit samples taken 250 ms apart. The averaged
raw value is rounded to an integer. Adjust the sampling interval and the
calibration endpoints in `include/BoardConfig.h`. The current dry
endpoint (3000) and wet endpoint (1200) are provisional simulation values.
The percentage is `100 * (dry - raw) / (dry - wet)`, clamped to 0–100%.
Invalid calibration yields `moisture=null` while preserving the raw reading.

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

HTTP 200 requires a complete JSON success envelope. Returned configuration
and commands are discarded. HTTP 401 or 403 pauses telemetry until restart.
HTTP 429 honors numeric `Retry-After` in the 10–300 second range and otherwise
waits 60 seconds. Network errors, TLS failures, malformed responses, and 5xx
responses wait at least 20 seconds. Other unexpected statuses wait 60
seconds. Redirects are rejected. The next eligible ten-second snapshot
provides fresh measurements for a retry.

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
control disabled. The API preview remains `IDLE` with a null source in both
builds. Simulation commands produce a separate `Pump sim` serial line.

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
readings. Phase 6 uses local settings only. HTTP transmission stays disabled
and the JSON preview keeps `pumpState` at `IDLE` and `pumpSource` at `null`.

To repeat the simulation, build `esp32dev-auto-sim` from `firmware/` and
temporarily select that environment's BIN and ELF in `wokwi.toml`. The
[manual Wokwi procedure](test/phase-6-verification.md#manual-wokwi-retest)
includes the steps to restore the default image afterward.

The soil and flow calibrations and priming limits are provisional. The current
hardware scope provides no tank-level protection. Physical relay polarity,
electrical compatibility, and independent shutdown through reset, brownout,
and a stalled firmware loop still require bench validation.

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
   Values above 3000 clamp to 0% and values below 1200 clamp to 100%.
   A raw zero still displays as valid with the provisional calibration.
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
