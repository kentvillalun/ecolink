import bcrypt from "bcryptjs";
import jwt from "jsonwebtoken";
import { prisma } from "../config/db.js";
import { normalizePhone } from "../utils/phone.js";
import { STATUS, sendSuccess, sendError, sendServerError } from "../utils/response.js";
import { activateSchema, loginSchema } from "../validators/auth.schema.js";

const MAX_FAILED_ATTEMPTS = 5;
const SALT_ROUNDS = 10;
const TOKEN_EXPIRY_DAYS = 7;

// Same message for every failure, so it never reveals whether a number exists
const ACTIVATE_ERROR =
  "Number or code is incorrect. Check the card from your provider.";

const LOGIN_ERROR = "Number or password is incorrect.";

// POST /api/auth/activate
const activate = async (req, res) => {
  try {
    const parsed = activateSchema.safeParse(req.body ?? {});

    if (!parsed.success) {
      return sendError(res, STATUS.BAD_REQUEST, parsed.error.issues[0].message);
    }

    const { phoneNumber, activationCode, password } = parsed.data;

    // Look up by phone: the code is stored hashed, so it cannot be searched
    const normalizedPhone = normalizePhone(phoneNumber);
    const user = normalizedPhone
      ? await prisma.user.findUnique({ where: { phoneNumber: normalizedPhone } })
      : null;

    const canActivate =
      user &&
      !user.activatedAt &&
      user.activationCodeHash &&
      user.activationExpiresAt > new Date() &&
      user.failedAttempts < MAX_FAILED_ATTEMPTS;

    if (!canActivate) {
      return sendError(res, STATUS.UNAUTHORIZED, ACTIVATE_ERROR);
    }

    const codeMatches = await bcrypt.compare(activationCode, user.activationCodeHash);

    if (!codeMatches) {
      await prisma.user.update({
        where: { id: user.id },
        data: { failedAttempts: { increment: 1 } },
      });
      return sendError(res, STATUS.UNAUTHORIZED, ACTIVATE_ERROR);
    }

    const passwordHash = await bcrypt.hash(password, SALT_ROUNDS);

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

// POST /api/auth/login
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
    const user = normalizedPhone
      ? await prisma.user.findUnique({ where: { phoneNumber: normalizedPhone } })
      : null;

    // An account that was never activated has no password yet, so it fails here too
    if (!user || !user.passwordHash) {
      return sendError(res, STATUS.UNAUTHORIZED, LOGIN_ERROR);
    }

    const passwordMatches = await bcrypt.compare(password, user.passwordHash);

    if (!passwordMatches) {
      return sendError(res, STATUS.UNAUTHORIZED, LOGIN_ERROR);
    }

    const token = jwt.sign({ id: user.id, role: user.role }, process.env.JWT_SECRET, {
      expiresIn: `${TOKEN_EXPIRY_DAYS}d`,
    });

    // "none" is needed in production when client and server are on different domains
    res.cookie("token", token, {
      httpOnly: true,
      secure: process.env.NODE_ENV === "production",
      sameSite: process.env.NODE_ENV === "production" ? "none" : "lax",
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

export { activate, login };
