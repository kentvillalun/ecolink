import express from "express";
import { activate, login } from "../controllers/auth.controller.js";
import { authLimiter } from "../middlewares/rateLimiter.js";

const router = express.Router();

router.post("/activate", authLimiter, activate);
router.post("/login", authLimiter, login);

export default router;
