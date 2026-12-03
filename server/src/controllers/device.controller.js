import { prisma } from "../config/db.js";
import { Prisma } from "../generated/prisma/client.js";
import {
  STATUS,
  sendSuccess,
  sendError,
  sendServerError,
} from "../utils/response.js";
import { readingsSchema, eventSchema } from "../validators/device.schema.js";

// The ESP32 posts here every ~10 seconds. We overwrite the device's single
// state row and answer with the current config (thresholds, limits, calibration).
const postReadings = async (req, res) => {
  try {
    const parsed = readingsSchema.safeParse(req.body ?? {});

    if (!parsed.success) {
      return sendError(res, STATUS.BAD_REQUEST, parsed.error.issues[0].message);
    }

    const data = parsed.data;

    // A failed sensor sends null or nothing. Store null on purpose: in an
    // update, undefined means "leave the column alone" and the old value stays.
    const state = {
      lastSeenAt: new Date(),
      soilMoisturePercent: data.soilMoisturePercent ?? null,
      soilRaw: data.soilRaw ?? null,
      temperatureC: data.temperatureC ?? null,
      humidityPercent: data.humidityPercent ?? null,
      flowRateLpm: data.flowRateLpm ?? null,
      pumpState: data.pumpState,
      pumpSource: data.pumpSource ?? null,
    };

    await prisma.deviceState.upsert({
      where: { deviceId: req.device.id },
      create: { deviceId: req.device.id, ...state },
      update: state,
    });

    // The device reports the manual run, so the request is done
    if (data.pumpState === "RUNNING" && data.pumpSource === "MANUAL") {
      await prisma.deviceCommand.deleteMany({
        where: { deviceId: req.device.id },
      });
    }

    // Offer the waiting manual run, unless the pump is already running
    const command =
      data.pumpState === "RUNNING"
        ? null
        : await prisma.deviceCommand.findFirst({
            where: { deviceId: req.device.id, expiresAt: { gt: new Date() } },
            orderBy: { createdAt: "desc" },
            select: { id: true, durationSeconds: true, expiresAt: true },
          });

    const { id, ...config } = req.device;

    return sendSuccess(res, STATUS.OK, { config, command });
  } catch (error) {
    return sendServerError(res, "Post readings error", error);
  }
};

// A watering that hit the runtime limit pauses the pump, so the farmer gets a
// PUMP_PAUSED alert. A later watering that reaches its target clears it.
// Only one alert is active at a time, and a retry of the same event must not
// create a second one.
const syncPumpPausedAlert = async (deviceId, event) => {
  if (event.stopReason === "RUNTIME_LIMIT") {
    const existing = await prisma.alert.findFirst({
      where: {
        deviceId,
        type: "PUMP_PAUSED",
        OR: [{ clearedAt: null }, { eventId: event.id }],
      },
    });

    if (!existing) {
      await prisma.alert.create({
        data: {
          deviceId,
          eventId: event.id,
          type: "PUMP_PAUSED",
          startedAt: event.endedAt ?? new Date(),
        },
      });
    }
  }

  if (event.stopReason === "TARGET_REACHED") {
    await prisma.alert.updateMany({
      where: { deviceId, type: "PUMP_PAUSED", clearedAt: null },
      data: { clearedAt: new Date() },
    });
  }
};

// The ESP32 posts each finished watering here. It keeps the record and retries
// until we answer 200, so the same event can arrive more than once. Upserting
// on (deviceId, eventId) makes a repeat update the same row, not add a new one.
const postEvent = async (req, res) => {
  try {
    const parsed = eventSchema.safeParse(req.body ?? {});

    if (!parsed.success) {
      return sendError(res, STATUS.BAD_REQUEST, parsed.error.issues[0].message);
    }

    const { eventId, ...data } = parsed.data;

    const fields = {
      startSource: data.startSource,
      stopReason: data.stopReason,
      startedAt: new Date(data.startedAt),
      endedAt: data.endedAt ? new Date(data.endedAt) : null,
      durationSeconds: data.durationSeconds ?? null,
      litres: data.litres ?? null,
      soilMoistureStartPercent: data.soilMoistureStartPercent ?? null,
      soilMoistureEndPercent: data.soilMoistureEndPercent ?? null,
      temperatureStartC: data.temperatureStartC ?? null,
      humidityStartPercent: data.humidityStartPercent ?? null,
      startThresholdPercent: data.startThresholdPercent,
      stopThresholdPercent: data.stopThresholdPercent,
      // A Json column needs Prisma.DbNull to store a real SQL NULL
      samples: data.samples ?? Prisma.DbNull,
    };

    // The device comes from the key, never from the request body
    const event = await prisma.event.upsert({
      where: { deviceId_eventId: { deviceId: req.device.id, eventId } },
      create: { deviceId: req.device.id, eventId, ...fields },
      update: fields,
    });

    await syncPumpPausedAlert(req.device.id, event);

    return sendSuccess(res, STATUS.OK, { eventId });
  } catch (error) {
    return sendServerError(res, "Post event error", error);
  }
};

export { postReadings, postEvent };
