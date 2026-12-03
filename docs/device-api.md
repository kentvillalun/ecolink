# Device API (ESP32 and server)

This is the contract between the ESP32 firmware and the EcoLink backend. It is written from the real server code (`server/src/routes/device.route.js`, `server/src/controllers/device.controller.js`, `server/src/validators/device.schema.js`) and the device simulator (`server/scripts/simulate-device.js`). If this file and the code disagree, the code wins. Tell the software lead.

## Quick facts

| Item | Value |
|---|---|
| Base URL | `https://ecolink-ptdi.onrender.com` (HTTPS only) |
| Endpoints | `POST /device/readings`, `POST /device/events` |
| Auth | Header `x-device-key: <DEVICE_KEY>` on every request |
| Body | JSON, header `Content-Type: application/json` |
| Send interval | Readings about every 10 seconds |
| Offline rule | The dashboard shows the device offline after 40 seconds without a readings post |
| Time format | UTC ISO 8601 with a trailing `Z`, for example `2026-12-04T02:30:00Z` |

The device key is given to you by the software lead (never commit it to the repo). The server stores only its hash.

## Rules the firmware must follow

1. **The ESP32 decides everything about the pump.** Automatic watering, the runtime limit and the cooldown must work with no Wi-Fi and no server. Never wait for the server before switching the pump.
2. **A server command is a request, not an order.** The ESP32 may refuse it (see "Water now").
3. **Events are safe to send twice.** The server upserts on `eventId`. Keep each finished watering and resend it until the server answers 200.
4. **Time needs NTP.** `startedAt` and `endedAt` are real timestamps. Sync the clock before the first watering.
5. **A failed sensor sends `null` (or leaves the field out).** Never send a made-up number.
6. **Use HTTPS.** The server is on Render. The first request after a long idle can take up to about a minute while it wakes up, so use a generous HTTP timeout and keep the pump logic running meanwhile.

## POST /device/readings

Send every ~10 seconds, also while the pump runs. It updates the live state and returns the current config and any waiting command.

| Field | Type | Notes |
|---|---|---|
| `soilMoisturePercent` | number 0 to 100, or null | |
| `soilRaw` | integer 0 to 4095, or null | 12-bit ADC value |
| `temperatureC` | number -40 to 80, or null | DHT22 |
| `humidityPercent` | number 0 to 100, or null | DHT22 |
| `flowRateLpm` | number 0 or more, or null | litres per minute |
| `pumpState` | `IDLE`, `RUNNING`, `COOLDOWN`, `FAULT` | **required** |
| `pumpSource` | `AUTO`, `MANUAL`, or null | null when the pump is not running |

Example request:

```json
{
  "soilMoisturePercent": 41.2,
  "soilRaw": 2260,
  "temperatureC": 31.4,
  "humidityPercent": 64.8,
  "flowRateLpm": 0,
  "pumpState": "IDLE",
  "pumpSource": null
}
```

Response 200, no command waiting:

```json
{
  "status": "success",
  "config": {
    "startThresholdPercent": 30,
    "stopThresholdPercent": 60,
    "runtimeLimitSeconds": 480,
    "cooldownSeconds": 1800,
    "pulsesPerLitre": null,
    "soilDryRaw": null,
    "soilWetRaw": null
  },
  "command": null
}
```

Response 200, with a "Water now" request waiting:

```json
{
  "status": "success",
  "config": {
    "startThresholdPercent": 30,
    "stopThresholdPercent": 60,
    "runtimeLimitSeconds": 480,
    "cooldownSeconds": 1800,
    "pulsesPerLitre": null,
    "soilDryRaw": null,
    "soilWetRaw": null
  },
  "command": {
    "id": "6f1c1c1e-0a0e-4c1b-9d1d-0f6f7a2b3c4d",
    "durationSeconds": 30,
    "expiresAt": "2026-12-04T02:30:45.000Z"
  }
}
```

Apply the `config` from every response (the farmer's thresholds and limits can change). The values are placeholders until they are measured on the real setup.

## POST /device/events

Send one finished watering. Create the record when the watering starts, keep it (in flash, so it survives a reboot), and send it when the watering ends. Resend until the server answers 200. After a 200, delete it from storage.

| Field | Type | Notes |
|---|---|---|
| `eventId` | string, 1 to 64 chars | **required.** Made by the ESP32 when the watering starts. Use 16 random hex chars from `esp_random()`, not a counter (a counter restarts after a reset and would collide) |
| `startSource` | `AUTO` or `MANUAL` | **required** |
| `stopReason` | `TARGET_REACHED`, `RUNTIME_LIMIT`, `MANUAL_STOP`, `SENSOR_FAULT`, `INTERRUPTED` | **required** |
| `startedAt` | UTC ISO time with `Z` | **required** |
| `endedAt` | UTC ISO time with `Z`, or null | null for INTERRUPTED |
| `durationSeconds` | integer, or null | null for INTERRUPTED |
| `litres` | number 0 or more, or null | null for INTERRUPTED |
| `soilMoistureStartPercent`, `soilMoistureEndPercent` | number 0 to 100, or null | |
| `temperatureStartC` | number -40 to 80, or null | at the start |
| `humidityStartPercent` | number 0 to 100, or null | at the start |
| `startThresholdPercent`, `stopThresholdPercent` | integer 0 to 100 | **required.** The thresholds in force when the watering started |
| `samples` | array of up to 300 points, or null | one point about every 5 seconds while the pump runs, for the History chart |

A sample is `{ "t": seconds since the start, "soilMoisturePercent": number or null, "flowRateLpm": number or null }`.

Example, an automatic watering that reached its target:

```json
{
  "eventId": "9f2a6c41b7d3e508",
  "startSource": "AUTO",
  "stopReason": "TARGET_REACHED",
  "startedAt": "2026-12-04T02:30:00Z",
  "endedAt": "2026-12-04T02:30:54Z",
  "durationSeconds": 54,
  "litres": 1.8,
  "soilMoistureStartPercent": 28,
  "soilMoistureEndPercent": 60.4,
  "temperatureStartC": 31.2,
  "humidityStartPercent": 65,
  "startThresholdPercent": 30,
  "stopThresholdPercent": 60,
  "samples": [
    { "t": 5, "soilMoisturePercent": 31, "flowRateLpm": 2 },
    { "t": 10, "soilMoisturePercent": 34, "flowRateLpm": 2.1 }
  ]
}
```

Example, a power cut during a watering (sent after the next boot):

```json
{
  "eventId": "1d4e8a7c20b9f356",
  "startSource": "AUTO",
  "stopReason": "INTERRUPTED",
  "startedAt": "2026-12-04T03:10:00Z",
  "endedAt": null,
  "durationSeconds": null,
  "litres": null,
  "soilMoistureStartPercent": 27,
  "soilMoistureEndPercent": null,
  "temperatureStartC": 30.8,
  "humidityStartPercent": 66,
  "startThresholdPercent": 30,
  "stopThresholdPercent": 60,
  "samples": null
}
```

To report INTERRUPTED, save a "watering in progress" record (with its `eventId`, start time and thresholds) to flash when the pump starts, and clear it when the watering ends. If the record is still there at boot, the power was cut: send the event above.

Response 200: `{ "status": "success", "eventId": "9f2a6c41b7d3e508" }`

Retry rules:
- **No answer or 5xx or a timeout:** keep the event and retry later.
- **400:** the event is invalid and retrying will not fix it. Log it and drop it, or it will block every event behind it.
- **401:** the key is wrong. Do not retry in a tight loop.

## Pump behavior

The pump is driven by the ESP32 using the `config` from the last response (use the last known config when offline).

| Situation | What to do |
|---|---|
| `IDLE` and soil is at or below `startThresholdPercent` | Start an AUTO watering |
| `RUNNING` (AUTO) and soil is at or above `stopThresholdPercent` | Stop, `stopReason = TARGET_REACHED` |
| `RUNNING` for `runtimeLimitSeconds` | Stop, `stopReason = RUNTIME_LIMIT` |
| A watering ended (any reason) | `COOLDOWN` for `cooldownSeconds`. No watering starts, except a manual one |
| Soil reading is null or impossible | Do not start the pump. If it is running, about 3 bad readings in a row: stop, `stopReason = SENSOR_FAULT` |
| Power cut during a watering | At boot, send an `INTERRUPTED` event |

The thresholds use hysteresis: start low (30), stop high (60). Do not start and stop around a single value.

## "Water now" (manual watering)

The farmer taps a button on the dashboard. The server saves a command, and hands it to the ESP32 in the **response to its next readings post**, so the pump can start up to about 10 seconds later. The command is valid for about 45 seconds. After that the server stops offering it.

When `command` is not null:

1. **Refuse** if `pumpState` is `RUNNING` or `FAULT`. Accept in `IDLE` or `COOLDOWN` (a manual run ignores the cooldown and the soil level).
2. **Refuse** if `command.id` equals the last command id you already started (remember it, in flash if you can). The same command must never run twice.
3. Start the pump with `startSource = MANUAL`, for `durationSeconds`. Never run longer than `runtimeLimitSeconds`.
4. **Post readings right away** with `pumpState = RUNNING` and `pumpSource = MANUAL`. This tells the server the command was taken, and it stops offering it.
5. When the time is up, stop with `stopReason = TARGET_REACHED` (the dashboard shows it as "Finished"), then start the cooldown as usual.

There is no manual stop in v1, so `MANUAL_STOP` is not sent.

## Sensors

- **Soil moisture (capacitive, ADC1):** higher raw = drier. Convert with the calibration from `config`: `percent = (soilDryRaw - raw) / (soilDryRaw - soilWetRaw) * 100`, clamped to 0 to 100. While `soilDryRaw` and `soilWetRaw` are null, use placeholders (the simulator uses 3000 dry and 1200 wet) and replace them once measured.
- **Flow (YF-S201):** count pulses. Litres = pulses / `pulsesPerLitre`. While `pulsesPerLitre` is null, use the nominal datasheet value (about 450 pulses per litre, to be verified) and calibrate against a measured container. The sensor reads reliably from about 1 L/min upward.
- **DHT22:** if the read fails (NaN), send `null` for temperature and humidity. Never send 0.

## Wiring notes that affect the code

- **Relay is active-low:** LOW = relay on = pump on. Set the pin HIGH **before** setting it as an output, so the pump does not pulse at boot. Avoid the strapping pins 0, 2, 5, 12 and 15 for the relay.
- **Soil sensor on an ADC1 pin** (GPIO 32 to 39). ADC2 does not work while Wi-Fi is on.
- **YF-S201 signal is about 5V** when powered at 5V, and the ESP32 pins are 3.3V only. Put a voltage divider on the signal wire (for example 10k in series and 20k to GND) before the ESP32 pin.
- Tie all grounds together (ESP32, relay module, sensors, buck converter output). The pump circuit has a flyback diode across the pump.

## Test it without the pump

With a placeholder key, post a reading and an event:

```
curl -X POST "$API_URL/device/readings" \
  -H "Content-Type: application/json" -H "x-device-key: $DEVICE_KEY" \
  -d '{"soilMoisturePercent":41.2,"pumpState":"IDLE","pumpSource":null}'
```

Check the answer has `config` and `command`. Then compare your firmware with the simulator (`pnpm simulate:device` in `server`), which follows these rules. A real device should produce the same log lines and the same dashboard result: Home shows the live values, and History shows each finished watering with its chart.

## Errors

| Status | Body | Meaning |
|---|---|---|
| 400 | `{ "error": "<message>" }` | A field is missing or invalid. The message names the first problem |
| 401 | `{ "error": "Missing device key" }` or `"Invalid device key"` | Wrong or missing `x-device-key` |
| 500 | `{ "error": "Something went wrong" }` | Server error. Retry later |

## Values still to be measured

- Pump flow with the real tubing (L/min), and the YF-S201 `pulsesPerLitre`.
- `soilDryRaw` and `soilWetRaw` for the real sensor and soil.
- `runtimeLimitSeconds` and `cooldownSeconds` for the real setup (the current 480 and 1800 are placeholders, normally about 1.5 to 2 times a normal watering for the limit).
