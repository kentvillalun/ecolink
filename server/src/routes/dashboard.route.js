import express from "express";
import {
  getOverview,
  getHistory,
  getHistoryDetail,
  startPump,
} from "../controllers/dashboard.controller.js";
import { authenticateFarmer } from "../middlewares/authMiddleware.js";

const router = express.Router();

router.get("/overview", authenticateFarmer, getOverview);
router.get("/history", authenticateFarmer, getHistory);
router.get("/history/:id", authenticateFarmer, getHistoryDetail);
router.post("/pump/start", authenticateFarmer, startPump);

export default router;
