# Phase 6 automatic irrigation verification

Phase 6B implements local automatic irrigation for the Wokwi GPIO 25 LED.
Phase 6C exercises the policy, controller, and preserved firmware features
with host mocks and three ESP32 builds. Phase 6D records the user's live
Wokwi results. Phase 6E reran the automated checks and restored the default
Wokwi image.

## Phase 6D user-reported Wokwi results

The user reported that all **14 of 14** scenarios behaved as expected. This
record is based on the user's report. The Phase 6E checks used host mocks,
the loopback fixture, compiler builds, and static image inspection.

| Scenario | User-reported result |
| --- | --- |
| 1. Safe startup | Pass |
| 2. Autonomous activation | Pass |
| 3. Three-reading qualification | Pass |
| 4. Hysteresis | Pass |
| 5. Target moisture shutdown | Pass |
| 6. Manual watering independence | Pass |
| 7. Overlapping request rejection | Pass |
| 8. Stop and rearm protection | Pass |
| 9. No-flow startup protection | Pass |
| 10. Flow loss protection | Pass |
| 11. Maximum runtime protection | Pass |
| 12. Fault recovery | Pass |
| 13. Reset protection | Pass |
| 14. Sensor and telemetry continuity | Pass |

## Phase 6E automated checks

Run from `firmware/` with host g++ on PATH:

```powershell
& "$env:USERPROFILE\.platformio\penv\Scripts\python.exe" -B test/pump/run.py
$pio = "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe"
& $pio run -e esp32dev -e esp32dev-pump-sim -e esp32dev-auto-sim
```

| Check | Final exit code | Coverage |
| --- | ---: | --- |
| Phase 5A and autonomous pump host runner | `0` | Exact start and stop thresholds, hysteresis, three-reading qualification, sample order, freshness and rollover, manual ownership, stop inhibition, cooldown, runtime limit, flow supervision, faults, and disarmed reset. |
| Seven negative build checks | `0` from the host runner | The compiler rejected the autonomous flag alone and both simulation modes combined with either physical flag or HTTP telemetry. |
| Standalone sensor and PCNT host regression | `0` | Soil averaging, calibration, DHT22 range and recovery, PCNT wrap, pulse rate, volume, and counter failures. |
| Integrated default, pump simulation, and autonomous host regressions | `0` each | Sensor scheduling, Wi-Fi timeout and recovery, heartbeat, CRLF, pump activity, and unchanged telemetry preview. The builds start no HTTP worker. |
| Mock HTTP transport and mock telemetry worker | `0` each | Parser, TLS date gates, timeout, redirects, malformed and partial replies, rate limits, stale and offline drops, and authentication pause. |
| Isolated loopback stub | `0` on full rerun | Ten success and error cases, including rate-limit delay, malformed replies, redirects, authentication, and request validation. |

The first Phase 6E loopback attempt exited `1` after a Windows socket abort
(`WinError 10053`). The full rerun passed all ten cases with the same assertions
and stub. The other Phase 6E regression groups passed on their first run.
The integrated, standalone sensor, and network checks used local fixtures
under ignored `.pio/`. Phase 6C had already corrected a host JSON snapshot
count and supplied a Windows `gmtime_r` shim for the mock HTTP harness.

### ESP32 builds and image checks

| PlatformIO environment | Result | RAM | Flash |
| --- | --- | ---: | ---: |
| `esp32dev` | Pass | 43,840 B (13.4%) | 753,757 B (57.5%) |
| `esp32dev-pump-sim` | Pass | 43,992 B (13.4%) | 756,861 B (57.7%) |
| `esp32dev-auto-sim` | Pass | 44,024 B (13.4%) | 758,061 B (57.8%) |

PlatformIO exited `0` using cached toolchains and libraries. Static BIN and
ELF inspection found pump code only in simulation builds and the automatic
policy only in the autonomous build. The three images exclude HTTP telemetry
transport. Both paths in `wokwi.toml` resolve to `.pio/build/esp32dev/`.
The default image reports `Pump control disabled.` and
`Telemetry transmission disabled.`. The pump and policy source files
were unchanged during Phase 6E.

## Manual Wokwi retest

1. Open `firmware/` in VS Code. Build the autonomous image from the
   `firmware/` PowerShell terminal with
   `& "$env:USERPROFILE\.platformio\penv\Scripts\platformio.exe" run -e esp32dev-auto-sim`.
   Temporarily point both paths in `wokwi.toml` at `firmware.bin` and
   `firmware.elf` under `.pio/build/esp32dev-auto-sim/`.
2. Run **Wokwi: Start Simulator**. Use the terminal at 115200 baud. Enter one
   command per line. It may forward input without showing the typed text.
   Leave the flow switch left to supply pulses. Check that the LED is dark
   and serial reports `Telemetry transmission disabled.` and
   `Automatic irrigation simulation ready. Use arm to enable.`
3. Set the potentiometer so serial reports below 30% (for example, raw
   `2700`). Leave it dry for three soil reports and confirm the LED stays off.
   Send `auto` to see the inhibited policy status. Send `arm`. Confirm the LED
   lights on the third new qualifying report and serial shows `RUNNING source=AUTO`.
4. Move the potentiometer into the 30–60% band (for example, raw `2100`) and
   wait for a soil report.
   Confirm the LED stays on. After a complete positive flow window, move the
   potentiometer above 60% (for example, raw `1650`). Confirm `COOLDOWN` with
   `TARGET_REACHED` and the LED turns off. Set the pot dry again to test a new
   start. Expect three new dry samples after cooldown before watering resumes. The host
   tests cover the exact 30% and 60% boundaries.
5. With healthy inputs and no active run, send `manual 6`. Check that serial
   reports `RUNNING source=MANUAL`. Raising soil moisture does not stop the
   manual run. Check for `MANUAL_COMPLETE` after six seconds. During an
   automatic run, `manual 6` must return `rejected: already running`.
6. Start another automatic run and send `stop` while the soil is dry.
   Confirm `LOCAL_STOP` and that the LED stays off after cooldown. Send
   `arm` and confirm three new reports are required. Restart Wokwi during a
   run and verify disarmed startup with the LED off.
7. Test three faults with dry soil. Start with the flow switch right and
   verify `NO_FLOW` at about four seconds. Then test cutting flow after a
   proven positive window and expect `NO_FLOW` after two consecutive complete
   zero windows. Finally hold dry with flow pulses present and expect
   `RUNTIME_LIMIT` at about 15 seconds. Between faults restore healthy inputs,
   send `clear`, verify the LED stays dark, and send `arm` for the next case.
8. Throughout, check the five-second heartbeat, sensor output, and ten-second
   telemetry preview. On current firmware, the Phase 7D JSON follows the
   simulated controller, with null source in every inactive state. The
   original Phase 6 test used `IDLE` and null for its entire preview.
   Invalid, stale, duplicate, and non-finite soil input cases use host mocks.
9. Stop Wokwi and restore both paths to `.pio/build/esp32dev/`. Restart Wokwi
   to check the default startup. Verify `Pump control disabled.`,
   `Telemetry transmission disabled.`, and that the LED stays off.

## Remaining limitations

- The soil and flow calibrations, four-second priming grace, and two-zero-window
  rule are provisional simulation settings. Verify calibration, probe position,
  minimum practical flow, and priming in the actual plumbing. A plausible stuck
  soil reading can pass the current validity checks.
- The firmware has no tank-level input. A positive flow
  count alone cannot prove that water has reached the plant.
- Relay polarity, ESP32 and driver electrical compatibility, and independent
  shutdown through reset, brownout, and stalled firmware require bench validation.
- HTTPS was checked with mock sockets and certificate date fixtures. A live
  HTTPS session with a trusted endpoint and time synchronization still needs
  verification. Integration with an isolated EcoLink backend and test database,
  including server configuration and commands, remains pending. The stricter
  Phase 6 start and immediate sensor-fault behavior stay local to the simulation.
