import { prisma } from "../config/db.js";
import {
  STATUS,
  sendSuccess,
  sendError,
  sendServerError,
} from "../utils/response.js";
import {
  historyQuerySchema,
  idParamSchema,
} from "../validators/dashboard.schema.js";
import { DAY_MS, dayKey, addDays } from "../utils/dates.js";

// The device is offline when its last post is older than this
// (the ESP32 sends about every 10 seconds).
const OFFLINE_AFTER_SECONDS = 40;

// A manual run request is dropped if the device has not picked it up by then
const COMMAND_EXPIRY_SECONDS = 45;

const RANGE_DAYS = { today: 1, "7d": 7, "30d": 30 };

const round1 = (number) => Math.round(number * 10) / 10;

// Online means the device posted recently. A device that never posted
// has no state yet, so it is offline.
const isDeviceOnline = (state, now) => {
  if (!state) return false;

  const secondsSinceLastPost = (now - state.lastSeenAt) / 1000;
  return secondsSinceLastPost < OFFLINE_AFTER_SECONDS;
};

// Shape of one watering for the detail page. Written out field by field so
// internal columns never leak to the client.
const toWateringDetail = (event) => ({
  id: event.id,
  startedAt: event.startedAt,
  endedAt: event.endedAt,
  durationSeconds: event.durationSeconds,
  litres: event.litres,
  // litres divided by minutes
  averageFlowLpm:
    event.litres != null && event.durationSeconds > 0
      ? round1(event.litres / (event.durationSeconds / 60))
      : null,
  startSource: event.startSource,
  stopReason: event.stopReason,
  soilMoistureStartPercent: event.soilMoistureStartPercent,
  soilMoistureEndPercent: event.soilMoistureEndPercent,
  temperatureStartC: event.temperatureStartC,
  humidityStartPercent: event.humidityStartPercent,
  startThresholdPercent: event.startThresholdPercent,
  stopThresholdPercent: event.stopThresholdPercent,
  samples: event.samples,
});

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

// History screen: totals plus one bucket per local day, newest first.
// GET /dashboard/history?range=today|7d|30d (default 7d)
const getHistory = async (req, res) => {
  try {
    const parsed = historyQuerySchema.safeParse(req.query);

    if (!parsed.success) {
      return sendError(res, STATUS.BAD_REQUEST, parsed.error.issues[0].message);
    }

    const device = await prisma.device.findUnique({
      where: { userId: req.user.id },
      select: { id: true },
    });

    if (!device) {
      return sendError(res, STATUS.NOT_FOUND, "No device found");
    }

    const dayCount = RANGE_DAYS[parsed.data.range];
    const todayKey = dayKey(new Date());

    // One bucket per day, including empty ones (the bar chart needs them)
    const buckets = new Map();
    for (let i = 0; i < dayCount; i++) {
      const date = addDays(todayKey, -i);
      buckets.set(date, { date, litres: 0, waterings: 0, items: [] });
    }

    // Fetch one extra day, then keep only the days that have a bucket. That
    // avoids turning "local midnight" into a UTC time.
    const since = new Date(Date.now() - (dayCount + 1) * DAY_MS);

    const [events, alerts] = await Promise.all([
      prisma.event.findMany({
        where: { deviceId: device.id, startedAt: { gte: since } },
        select: {
          id: true,
          startedAt: true,
          litres: true,
          durationSeconds: true,
          soilMoistureStartPercent: true,
          startSource: true,
          stopReason: true,
        },
      }),
      prisma.alert.findMany({
        where: { deviceId: device.id, startedAt: { gte: since } },
        select: {
          id: true,
          type: true,
          startedAt: true,
          clearedAt: true,
          event: { select: { stopReason: true } },
        },
      }),
    ]);

    const totals = { litres: 0, waterings: 0, pumpSeconds: 0, alerts: 0 };

    for (const event of events) {
      const bucket = buckets.get(dayKey(event.startedAt));
      if (!bucket) continue; // outside the range

      bucket.litres += event.litres ?? 0;
      bucket.waterings += 1;
      bucket.items.push({
        kind: "watering",
        id: event.id,
        time: event.startedAt,
        litres: event.litres,
        durationSeconds: event.durationSeconds,
        soilMoistureStartPercent: event.soilMoistureStartPercent,
        startSource: event.startSource,
        stopReason: event.stopReason,
      });

      totals.litres += event.litres ?? 0;
      totals.waterings += 1;
      totals.pumpSeconds += event.durationSeconds ?? 0;
    }

    for (const alert of alerts) {
      const bucket = buckets.get(dayKey(alert.startedAt));
      if (!bucket) continue;

      bucket.items.push({
        kind: "alert",
        id: alert.id,
        time: alert.startedAt,
        type: alert.type,
        clearedAt: alert.clearedAt,
        // Why the pump paused, when a watering caused it
        reason: alert.event?.stopReason ?? null,
      });

      totals.alerts += 1;
    }

    const days = [...buckets.values()].map((bucket) => ({
      ...bucket,
      litres: round1(bucket.litres),
      // Newest first inside the day
      items: bucket.items.sort((a, b) => b.time - a.time),
    }));

    return sendSuccess(res, STATUS.OK, {
      range: parsed.data.range,
      totals: { ...totals, litres: round1(totals.litres) },
      days,
    });
  } catch (error) {
    return sendServerError(res, "Get history error", error);
  }
};

// Detail page. The id can belong to a watering or an alert, and the answer
// says which one with `kind`. Both lookups include the device id, so a farmer
// can only open their own records.
const getHistoryDetail = async (req, res) => {
  try {
    const parsed = idParamSchema.safeParse(req.params);

    if (!parsed.success) {
      return sendError(res, STATUS.BAD_REQUEST, parsed.error.issues[0].message);
    }

    const { id } = parsed.data;

    const device = await prisma.device.findUnique({
      where: { userId: req.user.id },
      select: {
        id: true,
        cooldownSeconds: true,
      },
    });

    if (!device) {
      return sendError(res, STATUS.NOT_FOUND, "No device found");
    }

    const event = await prisma.event.findFirst({
      where: { id, deviceId: device.id },
    });

    if (event) {
      return sendSuccess(res, STATUS.OK, {
        kind: "watering",
        ...toWateringDetail(event),
      });
    }

    const alert = await prisma.alert.findFirst({
      where: { id, deviceId: device.id },
      include: { event: true },
    });

    if (alert) {
      return sendSuccess(res, STATUS.OK, {
        kind: "alert",
        id: alert.id,
        type: alert.type,
        startedAt: alert.startedAt,
        clearedAt: alert.clearedAt,
        cooldownSeconds: device.cooldownSeconds,
        watering: alert.event ? toWateringDetail(alert.event) : null,
      });
    }

    return sendError(res, STATUS.NOT_FOUND, "Not found");
  } catch (error) {
    return sendServerError(res, "Get history detail error", error);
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
      return sendError(res, STATUS.CONFLICT, "A manual run is already requested");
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

export { getOverview, getHistory, getHistoryDetail, startPump };
