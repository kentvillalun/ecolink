import express from "express";
import { activate, login, logout, me } from "../controllers/auth.controller.js";
import { authLimiter } from "../middlewares/rateLimiter.js";
import { authenticateFarmer } from "../middlewares/authMiddleware.js";

const router = express.Router();

router.post("/activate", authLimiter, activate);
router.post("/login", authLimiter, login);
router.get("/me", authenticateFarmer, me);
router.post("/logout", logout)

export default router;
