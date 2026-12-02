import * as z from "zod";

// A failed sensor sends null or leaves its field out, so every reading is optional.
const reading = (schema) => schema.nullable().optional();

export const readingsSchema = z.object({
  soilMoisturePercent: reading(z.number().min(0).max(100)),
  // 12-bit ADC on the ESP32
  soilRaw: reading(z.number().int().min(0).max(4095)),
  // DHT22 working range
  temperatureC: reading(z.number().min(-40).max(80)),
  humidityPercent: reading(z.number().min(0).max(100)),
  flowRateLpm: reading(z.number().min(0)),

  pumpState: z.enum(["IDLE", "RUNNING", "COOLDOWN", "FAULT"], {
    error: "Invalid pump state",
  }),
  pumpSource: reading(z.enum(["AUTO", "MANUAL"])),
});

const percent = z.number().min(0).max(100);

const sampleSchema = z.object({
  // seconds since the watering started
  t: z.number().int().min(0),
  soilMoisturePercent: reading(percent),
  flowRateLpm: reading(z.number().min(0)),
});

// A finished watering. The ESP32 builds this and retries until the server
// answers 200, so it must be safe to receive twice.
export const eventSchema = z.object({
  // Made by the ESP32 when the watering starts
  eventId: z
    .string({ error: "Missing event id" })
    .trim()
    .min(1, { error: "Missing event id" })
    .max(64, { error: "Event id is too long" }),

  startSource: z.enum(["AUTO", "MANUAL"], { error: "Invalid start source" }),
  stopReason: z.enum(
    [
      "TARGET_REACHED",
      "RUNTIME_LIMIT",
      "MANUAL_STOP",
      "SENSOR_FAULT",
      "INTERRUPTED",
    ],
    { error: "Invalid stop reason" },
  ),

  startedAt: z.iso.datetime({ error: "Invalid start time" }),
  // Unknown after a power cut (INTERRUPTED)
  endedAt: reading(z.iso.datetime({ error: "Invalid end time" })),
  durationSeconds: reading(z.number().int().min(0)),
  litres: reading(z.number().min(0)),

  soilMoistureStartPercent: reading(percent),
  soilMoistureEndPercent: reading(percent),
  temperatureStartC: reading(z.number().min(-40).max(80)),
  humidityStartPercent: reading(percent),

  startThresholdPercent: z.number().int().min(0).max(100),
  stopThresholdPercent: z.number().int().min(0).max(100),

  // Capped so a bad device cannot fill the database
  samples: reading(z.array(sampleSchema).max(300)),
});
