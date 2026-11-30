import { rateLimit, MINUTE } from "express-rate-limit";
import { STATUS, sendError } from "../utils/response.js";

// Shared by activate and login: one counter per IP covers both routes
export const authLimiter = rateLimit({
  windowMs: 15 * MINUTE,
  limit: 10,
  standardHeaders: "draft-8",
  legacyHeaders: false,
  handler: (_req, res) =>
    sendError(res, STATUS.TOO_MANY_REQUESTS, "Too many attempts. Try again later."),
});
