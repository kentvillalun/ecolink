// Pretends to be the ESP32, so the dashboard can be built and tested without hardware.
// It talks to the real server the same way the firmware will.
// Usage: pnpm simulate:device   (needs DEVICE_KEY in server/.env, the plain key from seed:farmer)
// Optional in server/.env: API_URL, SOIL_START (starting soil %), DRY_RATE (soil % lost per second)
import "dotenv/config";
import crypto from "crypto";

const API_URL = process.env.API_URL ?? "http://localhost:5001";
const DEVICE_KEY = process.env.DEVICE_KEY;

const SEND_SECONDS = 10; // how often the ESP32 posts its readings
const SAMPLE_SECONDS = 5; // one chart point while the pump runs
const DRY_RATE = Number(process.env.DRY_RATE ?? 0.05); // soil % lost per second (faster than real, so demos are quick)
const WET_RATE = 0.6; // soil % gained per second while the pump runs
const FLOW_LPM = 2; // litres per minute while the pump runs

// The server sends the real config back on every post. These are used until then.
const sim = {
  config: {
    startThresholdPercent: 30,
    stopThresholdPercent: 60,
    runtimeLimitSeconds: 480,
    cooldownSeconds: 1800,
    soilDryRaw: null,
    soilWetRaw: null,
  },
  soil: Number(process.env.SOIL_START ?? 40),
  temperature: 31,
  humidity: 65,
  flow: 0,
  run: null, // the watering in progress, or null
  cooldownLeft: 0, // seconds
  lastCommandId: null,
  cooldownHintShown: false,
  pendingEvents: [], // finished waterings the server has not confirmed yet
};

const round1 = (number) => Math.round(number * 10) / 10;
const log = (message) =>
  console.log(`[${new Date().toLocaleTimeString()}] ${message}`);

const getPumpState = () => {
  if (sim.run) return "RUNNING";
  if (sim.cooldownLeft > 0) return "COOLDOWN";
  return "IDLE";
};

// POST to the server. Returns the JSON, or null if it failed (like a Wi-Fi drop).
const post = async (path, body) => {
  try {
    const response = await fetch(`${API_URL}${path}`, {
      method: "POST",
      headers: { "Content-Type": "application/json", "x-device-key": DEVICE_KEY },
      body: JSON.stringify(body),
    });
    const result = await response.json();

    if (!response.ok) {
      log(`${path} failed: ${response.status} ${result.error}`);
      return null;
    }

    return result;
  } catch {
    log(`${path} failed: no connection`);
    return null;
  }
};

const startRun = (source, manualSeconds) => {
  sim.run = {
    eventId: crypto.randomBytes(8).toString("hex"),
    source,
    manualSeconds,
    startedAt: new Date(),
    elapsed: 0,
    litres: 0,
    soilStart: sim.soil,
    temperatureStart: sim.temperature,
    humidityStart: sim.humidity,
    startThreshold: sim.config.startThresholdPercent,
    stopThreshold: sim.config.stopThresholdPercent,
    samples: [],
  };
  log(`Pump ON (${source})`);
};

// Why the watering should stop now, or null to keep going
const getStopReason = () => {
  const { run, config } = sim;

  if (run.elapsed >= config.runtimeLimitSeconds) return "RUNTIME_LIMIT";
  // A manual run has no soil target, it just ends after its duration
  if (run.source === "MANUAL" && run.elapsed >= run.manualSeconds) {
    return "TARGET_REACHED";
  }
  if (run.source === "AUTO" && sim.soil >= config.stopThresholdPercent) {
    return "TARGET_REACHED";
  }

  return null;
};

const finishRun = async (stopReason) => {
  const { run } = sim;

  sim.pendingEvents.push({
    eventId: run.eventId,
    startSource: run.source,
    stopReason,
    startedAt: run.startedAt.toISOString(),
    endedAt: new Date().toISOString(),
    durationSeconds: run.elapsed,
    litres: Math.round(run.litres * 100) / 100,
    soilMoistureStartPercent: round1(run.soilStart),
    soilMoistureEndPercent: round1(sim.soil),
    temperatureStartC: round1(run.temperatureStart),
    humidityStartPercent: round1(run.humidityStart),
    startThresholdPercent: run.startThreshold,
    stopThresholdPercent: run.stopThreshold,
    samples: run.samples,
  });

  sim.run = null;
  sim.flow = 0;
  sim.cooldownLeft = sim.config.cooldownSeconds;
  log(`Pump OFF (${stopReason})`);

  await sendReadings();
  await flushEvents();
};

// Post the readings, and read the config and any "water now" command from the answer
const sendReadings = async () => {
  const { config } = sim;
  const dryRaw = config.soilDryRaw ?? 3000;
  const wetRaw = config.soilWetRaw ?? 1200;

  const result = await post("/device/readings", {
    soilMoisturePercent: round1(sim.soil),
    soilRaw: Math.round(dryRaw - (sim.soil / 100) * (dryRaw - wetRaw)),
    temperatureC: round1(sim.temperature),
    humidityPercent: round1(sim.humidity),
    flowRateLpm: round1(sim.flow),
    pumpState: getPumpState(),
    pumpSource: sim.run ? sim.run.source : null,
  });

  if (!result) return;

  const cooldownText = sim.cooldownLeft > 0 ? ` (${sim.cooldownLeft}s left)` : "";
  log(`Sent: soil ${round1(sim.soil)}%, pump ${getPumpState()}${cooldownText}`);
  sim.config = result.config;

  // The soil dries faster here than in real life, so a long cooldown looks like a stuck pump
  if (!sim.cooldownHintShown && sim.config.cooldownSeconds > 120) {
    sim.cooldownHintShown = true;
    log(`Cooldown is ${sim.config.cooldownSeconds}s. For demos, set Device.cooldownSeconds to about 60.`);
  }

  // A command is a request. Only start if the pump is free, and never twice for the same id.
  const { command } = result;
  if (command && command.id !== sim.lastCommandId && !sim.run) {
    sim.lastCommandId = command.id;
    startRun("MANUAL", command.durationSeconds);
    // Tell the server right away that the pump is on
    await sendReadings();
  }
};

// Send finished waterings until the server confirms each one
const flushEvents = async () => {
  while (sim.pendingEvents.length > 0) {
    const result = await post("/device/events", sim.pendingEvents[0]);
    if (!result) return;

    sim.pendingEvents.shift();
    log("Watering saved on the server");
  }
};

// One second of the simulated world
const tick = async () => {
  sim.temperature += (Math.random() - 0.5) * 0.1;
  sim.humidity += (Math.random() - 0.5) * 0.2;

  if (sim.run) {
    sim.run.elapsed += 1;
    sim.flow = FLOW_LPM + (Math.random() - 0.5) * 0.2;
    sim.soil = Math.min(100, sim.soil + WET_RATE);
    sim.run.litres += sim.flow / 60;

    if (sim.run.elapsed % SAMPLE_SECONDS === 0) {
      sim.run.samples.push({
        t: sim.run.elapsed,
        soilMoisturePercent: round1(sim.soil),
        flowRateLpm: round1(sim.flow),
      });
    }

    const stopReason = getStopReason();
    if (stopReason) await finishRun(stopReason);
    return;
  }

  sim.flow = 0;
  sim.soil = Math.max(0, sim.soil - DRY_RATE);

  if (sim.cooldownLeft > 0) {
    sim.cooldownLeft -= 1;
  } else if (sim.soil <= sim.config.startThresholdPercent) {
    log(`Soil ${round1(sim.soil)}% is at or below ${sim.config.startThresholdPercent}%`);
    startRun("AUTO");
    await sendReadings();
  }
};

if (!DEVICE_KEY) {
  console.error("Missing DEVICE_KEY. Add it to server/.env (the plain key from seed:farmer).");
  process.exit(1);
}

log(`Simulating the ESP32, sending to ${API_URL}`);
setInterval(tick, 1000);
setInterval(async () => {
  await sendReadings();
  await flushEvents();
}, SEND_SECONDS * 1000);
sendReadings();
