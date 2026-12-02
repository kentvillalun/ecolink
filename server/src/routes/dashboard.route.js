import express from "express";
import {
  getOverview,
  getHistory,
  getHistoryDetail,
} from "../controllers/dashboard.controller.js";
import { authenticateFarmer } from "../middlewares/authMiddleware.js";

const router = express.Router();

router.get("/overview", authenticateFarmer, getOverview);
router.get("/history", authenticateFarmer, getHistory);
router.get("/history/:id", authenticateFarmer, getHistoryDetail);

export default router;
