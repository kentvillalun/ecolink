import { Router } from "express";
import { prisma } from "../config/db.js";

const router = Router();

router.get("/health", async (_req, res) => {
  try {
    await prisma.$queryRaw`SELECT 1`;
    res.json({ status: "ok", service: "ecolink-server", db: "connected" });
  } catch (error) {
    console.error("Health check: database unreachable:", error.message);
    res.status(503).json({ status: "degraded", service: "ecolink-server", db: "unreachable" });
  }
});

export default router;
