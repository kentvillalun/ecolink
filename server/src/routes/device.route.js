import express from "express";
import { postReadings, postEvent } from "../controllers/device.controller.js";
import { authenticateDevice } from "../middlewares/deviceAuthMiddleware.js";

const router = express.Router();

router.post("/readings", authenticateDevice, postReadings);
router.post("/events", authenticateDevice, postEvent);

export default router;
