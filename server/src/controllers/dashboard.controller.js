import { prisma } from "../config/db.js";
import {
  STATUS,
  sendSuccess,
  sendError,
  sendServerError,
} from "../utils/response.js";
import { DAY_MS, dayKey } from "../utils/dates.js";
import { round1 } from "../utils/numbers.js";
import { isDeviceOnline } from "../utils/deviceStatus.js";

// A manual run request is dropped if the device has not picked it up by then
const COMMAND_EXPIRY_SECONDS = 45;

// Home screen: live state, today's water, last watering, active alerts
const getOverview = async (req, res) => {
  try {
    const device = await prisma.device.findUnique({
      where: { userId: req.user.id },
      select: {
        id: true,
        name: true,
        startThresholdPercent: true,
        stopThresholdPercent: true,
        runtimeLimitSeconds: true,
        cooldownSeconds: true,
        user: { select: { name: true } },
        state: true,
        alerts: {
          where: { clearedAt: null },
          orderBy: { startedAt: "desc" },
          select: { id: true, type: true, startedAt: true, eventId: true },
        },
      },
    });

    if (!device) {
      return sendError(res, STATUS.NOT_FOUND, "No device found");
    }

    const now = new Date();
    const todayKey = dayKey(now);
    const state = device.state;

    const online = isDeviceOnline(state, now);

    // Last 2 days of waterings is enough to find everything from today
    const [recentEvents, lastEvent] = await Promise.all([
      prisma.event.findMany({
        where: {
          deviceId: device.id,
          startedAt: { gte: new Date(now.getTime() - 2 * DAY_MS) },
        },
        select: { startedAt: true, litres: true },
      }),
      prisma.event.findFirst({
        where: { deviceId: device.id },
        orderBy: { startedAt: "desc" },
        select: { id: true, startedAt: true, endedAt: true, litres: true },
      }),
    ]);

    const todayEvents = recentEvents.filter(
      (event) => dayKey(event.startedAt) === todayKey,
    );

    // When the pump may run again, shown on the "paused" Home state.
    // Only known while the pump is cooling down after a finished watering.
    let resumesAt = null;

    if (state && state.pumpState === "COOLDOWN" && lastEvent?.endedAt) {
      const cooldownMs = device.cooldownSeconds * 1000;
      resumesAt = new Date(lastEvent.endedAt.getTime() + cooldownMs);
    }

    return sendSuccess(res, STATUS.OK, {
      serverTime: now,
      user: { name: device.user.name },
      device: {
        name: device.name,
        online,
        lastSeenAt: state?.lastSeenAt ?? null,
      },
      // The last known values. When the device is offline these are old.
      state: state
        ? {
            soilMoisturePercent: state.soilMoisturePercent,
            temperatureC: state.temperatureC,
            humidityPercent: state.humidityPercent,
            flowRateLpm: state.flowRateLpm,
            pumpState: state.pumpState,
            pumpSource: state.pumpSource,
          }
        : null,
      resumesAt,
      thresholds: {
        startPercent: device.startThresholdPercent,
        stopPercent: device.stopThresholdPercent,
        runtimeLimitSeconds: device.runtimeLimitSeconds,
        cooldownSeconds: device.cooldownSeconds,
      },
      today: {
        litres: round1(
          todayEvents.reduce((sum, event) => sum + (event.litres ?? 0), 0),
        ),
        waterings: todayEvents.length,
      },
      lastWatering: lastEvent
        ? {
            id: lastEvent.id,
            startedAt: lastEvent.startedAt,
            litres: lastEvent.litres,
          }
        : null,
      alerts: device.alerts,
    });
  } catch (error) {
    return sendServerError(res, "Get overview error", error);
  }
};

// "Water now" for demos. We only save the request. The ESP32 picks it up in
// the response to its next readings post, so it can take up to ~10 seconds.
// A manual run skips the cooldown and the soil check and runs for a fixed
// time, but the ESP32 still decides whether it is safe to start.
const startPump = async (req, res) => {
  try {
    const device = await prisma.device.findUnique({
      where: { userId: req.user.id },
      select: {
        id: true,
        runtimeLimitSeconds: true,
        manualRunSeconds: true,
        state: { select: { lastSeenAt: true, pumpState: true } },
      },
    });

    if (!device) {
      return sendError(res, STATUS.NOT_FOUND, "No device found");
    }

    const now = new Date();
    const state = device.state;

    if (!isDeviceOnline(state, now)) {
      return sendError(res, STATUS.CONFLICT, "The device is offline");
    }

    if (state.pumpState === "RUNNING") {
      return sendError(res, STATUS.CONFLICT, "The pump is already running");
    }

    if (state.pumpState === "FAULT") {
      return sendError(res, STATUS.CONFLICT, "The pump has a fault");
    }

    // Clear old requests first, so anything left is still waiting
    await prisma.deviceCommand.deleteMany({
      where: { deviceId: device.id, expiresAt: { lte: now } },
    });

    const waiting = await prisma.deviceCommand.findFirst({
      where: { deviceId: device.id },
    });

    if (waiting) {
      return sendError(
        res,
        STATUS.CONFLICT,
        "A manual run is already requested",
      );
    }

    const command = await prisma.deviceCommand.create({
      data: {
        deviceId: device.id,
        // Never longer than the runtime limit
        durationSeconds: Math.min(
          device.manualRunSeconds,
          device.runtimeLimitSeconds,
        ),
        expiresAt: new Date(now.getTime() + COMMAND_EXPIRY_SECONDS * 1000),
      },
      select: { id: true, durationSeconds: true, expiresAt: true },
    });

    return sendSuccess(res, STATUS.ACCEPTED, { command });
  } catch (error) {
    return sendServerError(res, "Start pump error", error);
  }
};

export { getOverview, startPump };
