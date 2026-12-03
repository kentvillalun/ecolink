import "dotenv/config";
import express from "express";
import cors from "cors";
import { connectDB, disconnectDB } from "./config/db.js";
import healthRoute from "./routes/health.route.js";
import authRoute from "./routes/auth.route.js";
import deviceRoute from "./routes/device.route.js";
import dashboardRoute from "./routes/dashboard.route.js";
import historyRoute from "./routes/history.route.js";
import cookieParser from "cookie-parser";

connectDB();

const app = express();

// Render puts a proxy in front of the server. Trust one hop so req.ip is the
// real client address, which the rate limiter relies on.
app.set("trust proxy", 1);

app.use(
  cors({
    origin: process.env.CORS_ORIGIN || "http://localhost:3000",
    methods: ["GET", "POST", "PUT", "DELETE", "PATCH", "OPTIONS"],
    allowedHeaders: ["Content-Type", "Authorization"],
    credentials: true,
  }),
);

app.use(express.json());
app.use(cookieParser());

app.use(healthRoute);
app.use("/auth", authRoute);
app.use("/device", deviceRoute);
app.use("/dashboard/history", historyRoute);
app.use("/dashboard", dashboardRoute);

const PORT = process.env.PORT || 5001;
const server = app.listen(PORT, () => {
  console.log("Server running on " + PORT);
});

process.on("unhandledRejection", (err) => {
  console.error("Unhandled Rejection:", err);
  server.close(async () => {
    await disconnectDB();
    process.exit(1);
  });
});

process.on("uncaughtException", async (err) => {
  console.error("Uncaught Exception:", err);
  await disconnectDB();
  process.exit(1);
});

process.on("SIGTERM", async () => {
  console.log("SIGTERM received, shutting down gracefully");
  server.close(async () => {
    await disconnectDB();
    process.exit(0);
  });
});
