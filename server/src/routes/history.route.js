import express from "express";
import {
  getHistory,
  getHistoryDetail,
} from "../controllers/history.controller.js";
import { authenticateFarmer } from "../middlewares/authMiddleware.js";

const router = express.Router();

// Mounted at /dashboard/history
router.get("/", authenticateFarmer, getHistory);
router.get("/:id", authenticateFarmer, getHistoryDetail);

export default router;
