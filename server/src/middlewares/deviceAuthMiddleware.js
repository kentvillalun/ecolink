import crypto from "crypto";
import { prisma } from "../config/db.js";
import { STATUS, sendError, sendServerError } from "../utils/response.js";

const authenticateDevice = async (req, res, next) => {
  try {
    const deviceKey = req.headers["x-device-key"];

    if (!deviceKey || typeof deviceKey !== "string") {
      return sendError(res, STATUS.UNAUTHORIZED, "Missing device key");
    }

    // Same hash the seed script stores. The key is long and random,
    // so a fast hash is enough (bcrypt is for human passwords).
    const deviceKeyHash = crypto
      .createHash("sha256")
      .update(deviceKey)
      .digest("hex");

    // Load the config here so the controller can send it back to the ESP32
    // without a second query.
    const device = await prisma.device.findUnique({
      where: { deviceKeyHash },
      select: {
        id: true,
        startThresholdPercent: true,
        stopThresholdPercent: true,
        runtimeLimitSeconds: true,
        cooldownSeconds: true,
        pulsesPerLitre: true,
        soilDryRaw: true,
        soilWetRaw: true,
      },
    });

    if (!device) {
      return sendError(res, STATUS.UNAUTHORIZED, "Invalid device key");
    }

    req.device = device;
    next();
  } catch (error) {
    return sendServerError(res, "Authenticate device error", error);
  }
};

export { authenticateDevice };
