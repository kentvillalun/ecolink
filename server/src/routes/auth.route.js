import express from "express";
import {
  activate,
  login,
  logout,
  me,
  updateName,
} from "../controllers/auth.controller.js";
import { authLimiter } from "../middlewares/rateLimiter.js";
import { authenticateFarmer } from "../middlewares/authMiddleware.js";

const router = express.Router();

router.post("/activate", authLimiter, activate);
router.post("/login", authLimiter, login);
router.get("/me", authenticateFarmer, me);
router.patch("/me", authenticateFarmer, updateName);
router.post("/logout", logout)

export default router;
