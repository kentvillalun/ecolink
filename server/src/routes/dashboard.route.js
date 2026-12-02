import express from "express";
import { getOverview, startPump } from "../controllers/dashboard.controller.js";
import { authenticateFarmer } from "../middlewares/authMiddleware.js";

const router = express.Router();

router.get("/overview", authenticateFarmer, getOverview);
router.post("/pump/start", authenticateFarmer, startPump);

export default router;
