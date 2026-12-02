import bcrypt from "bcryptjs";
import jwt from "jsonwebtoken";
import { prisma } from "../config/db.js";
import { normalizePhone } from "../utils/phone.js";
import {
  STATUS,
  sendSuccess,
  sendError,
  sendServerError,
} from "../utils/response.js";
import {
  activateSchema,
  loginSchema,
  updateNameSchema,
} from "../validators/auth.schema.js";
import { isDeviceOnline } from "../utils/deviceStatus.js";

const TOKEN_EXPIRY_DAYS = Number(process.env.TOKEN_EXPIRY_DAYS) || 7;
// Same message for every failure, so it never reveals whether a number exists

const LOGIN_ERROR = "Number or password is incorrect.";

const cookieOptions = {
  httpOnly: true,
  secure: process.env.NODE_ENV === "production",
  sameSite: process.env.NODE_ENV === "production" ? "none" : "lax",
};

const activate = async (req, res) => {
  try {
    const parsed = activateSchema.safeParse(req.body ?? {});

    if (!parsed.success) {
      return sendError(res, STATUS.BAD_REQUEST, parsed.error.issues[0].message);
    }

    const { phoneNumber, activationCode, password } = parsed.data;

    const normalizedPhone = normalizePhone(phoneNumber);
    const user = await prisma.user.findUnique({
      where: { phoneNumber: normalizedPhone },
    });

    const canActivate =
      user &&
      !user.activatedAt &&
      user.activationCodeHash &&
      user.activationExpiresAt > new Date() &&
      user.failedAttempts < 5;

    if (!canActivate) {
      return sendError(
        res,
        STATUS.UNAUTHORIZED,
        "Number or code is incorrect. Check the card from your provider.",
      );
    }

    const codeMatches = await bcrypt.compare(
      activationCode,
      user.activationCodeHash,
    );

    if (!codeMatches) {
      await prisma.user.update({
        where: { id: user.id },
        data: { failedAttempts: { increment: 1 } },
      });
      return sendError(
        res,
        STATUS.UNAUTHORIZED,
        "Number or code is incorrect. Check the card from your provider.",
      );
    }

    const passwordHash = await bcrypt.hash(password, 10);

    // Clearing the code is what makes it single use
    await prisma.user.update({
      where: { id: user.id },
      data: {
        passwordHash,
        activatedAt: new Date(),
        activationCodeHash: null,
        activationExpiresAt: null,
        failedAttempts: 0,
      },
    });

    return sendSuccess(res, STATUS.OK, {
      message: "Account activated. You can log in now.",
    });
  } catch (error) {
    return sendServerError(res, "Activate error", error);
  }
};

const login = async (req, res) => {
  try {
    const parsed = loginSchema.safeParse(req.body ?? {});

    if (!parsed.success) {
      return sendError(res, STATUS.BAD_REQUEST, parsed.error.issues[0].message);
    }

    const { phoneNumber, password } = parsed.data;

    if (!process.env.JWT_SECRET) {
      throw new Error("JWT_SECRET is not configured");
    }

    const normalizedPhone = normalizePhone(phoneNumber);
    const user = await prisma.user.findUnique({
      where: { phoneNumber: normalizedPhone },
    });

    // An account that was never activated has no password yet, so it fails here too
    if (!user || !user.passwordHash) {
      return sendError(res, STATUS.UNAUTHORIZED, LOGIN_ERROR);
    }

    const passwordMatches = await bcrypt.compare(password, user.passwordHash);

    if (!passwordMatches) {
      return sendError(res, STATUS.UNAUTHORIZED, LOGIN_ERROR);
    }

    const token = jwt.sign(
      { id: user.id, role: user.role },
      process.env.JWT_SECRET,
      {
        expiresIn: `${TOKEN_EXPIRY_DAYS}d`,
      },
    );

    // "none" is needed in production when client and server are on different domains
    res.cookie("token", token, {
      ...cookieOptions,
      maxAge: TOKEN_EXPIRY_DAYS * 24 * 60 * 60 * 1000,
    });

    return sendSuccess(res, STATUS.OK, {
      data: {
        id: user.id,
        name: user.name,
        role: user.role,
        phoneNumber: user.phoneNumber,
      },
    });
  } catch (error) {
    return sendServerError(res, "Login error", error);
  }
};

const me = async (req, res) => {
  try {
    const { id } = req.user ?? {};

    const user = await prisma.user.findUnique({
      where: { id },
      select: {
        id: true,
        name: true,
        role: true,
        phoneNumber: true,
        device: {
          select: {
            name: true,
            startThresholdPercent: true,
            stopThresholdPercent: true,
            state: { select: { lastSeenAt: true } },
          },
        },
      },
    });

    if (!user) {
      return sendError(res, STATUS.NOT_FOUND, "User not found");
    }

    const { device, ...account } = user;

    sendSuccess(res, STATUS.OK, {
      data: {
        ...account,
        // null when the account has no device
        device: device
          ? {
              name: device.name,
              online: isDeviceOnline(device.state, new Date()),
              lastSeenAt: device.state?.lastSeenAt ?? null,
              startThresholdPercent: device.startThresholdPercent,
              stopThresholdPercent: device.stopThresholdPercent,
            }
          : null,
      },
    });
  } catch (error) {
    return sendServerError(res, "Me error", error);
  }
};

// Lets the farmer set their own name (it starts empty)
const updateName = async (req, res) => {
  try {
    const parsed = updateNameSchema.safeParse(req.body ?? {});

    if (!parsed.success) {
      return sendError(res, STATUS.BAD_REQUEST, parsed.error.issues[0].message);
    }

    const user = await prisma.user.update({
      where: { id: req.user.id },
      data: { name: parsed.data.name },
      select: { name: true },
    });

    sendSuccess(res, STATUS.OK, { data: user });
  } catch (error) {
    return sendServerError(res, "Update name error", error);
  }
};

const logout = async (req, res) => {
  const token = req.cookies.token;

  res.clearCookie("token", cookieOptions);

  if (!token) {
    return sendSuccess(res, STATUS.OK, { message: "User already logged out" });
  }

  try {
    const decode = jwt.decode(token);

    if (decode?.exp) {
      await prisma.blackListedToken.upsert({
        where: { token },
        update: {},
        create: {
          token,
          expiresAt: new Date(decode.exp * 1000),
        },
      });
    }

    return sendSuccess(res, STATUS.OK, { message: "Logout successful" });
  } catch (error) {
    return sendServerError(res, "Logout error", error);
  }
};

export { activate, login, me, updateName, logout };
