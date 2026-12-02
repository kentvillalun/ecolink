-- CreateEnum
CREATE TYPE "PumpState" AS ENUM ('IDLE', 'RUNNING', 'COOLDOWN', 'FAULT');

-- CreateEnum
CREATE TYPE "PumpSource" AS ENUM ('AUTO', 'MANUAL');

-- CreateEnum
CREATE TYPE "EventStopReason" AS ENUM ('TARGET_REACHED', 'RUNTIME_LIMIT', 'MANUAL_STOP', 'SENSOR_FAULT', 'INTERRUPTED');

-- CreateEnum
CREATE TYPE "AlertType" AS ENUM ('PUMP_PAUSED', 'SENSOR_PROBLEM', 'DEVICE_OFFLINE');

-- AlterTable
ALTER TABLE "Device" ADD COLUMN     "cooldownSeconds" INTEGER NOT NULL DEFAULT 1800,
ADD COLUMN     "pulsesPerLitre" DOUBLE PRECISION,
ADD COLUMN     "runtimeLimitSeconds" INTEGER NOT NULL DEFAULT 480,
ADD COLUMN     "soilDryRaw" INTEGER,
ADD COLUMN     "soilWetRaw" INTEGER,
ADD COLUMN     "startThresholdPercent" INTEGER NOT NULL DEFAULT 30,
ADD COLUMN     "stopThresholdPercent" INTEGER NOT NULL DEFAULT 60,
ADD COLUMN     "updatedAt" TIMESTAMP(3);

-- CreateTable
CREATE TABLE "DeviceState" (
    "deviceId" UUID NOT NULL,
    "lastSeenAt" TIMESTAMP(3) NOT NULL DEFAULT CURRENT_TIMESTAMP,
    "soilMoisturePercent" DOUBLE PRECISION,
    "soilRaw" INTEGER,
    "temperatureC" DOUBLE PRECISION,
    "humidityPercent" DOUBLE PRECISION,
    "flowRateLpm" DOUBLE PRECISION,
    "pumpState" "PumpState" NOT NULL DEFAULT 'IDLE',
    "pumpSource" "PumpSource",

    CONSTRAINT "DeviceState_pkey" PRIMARY KEY ("deviceId")
);

-- CreateTable
CREATE TABLE "Event" (
    "id" UUID NOT NULL DEFAULT gen_random_uuid(),
    "deviceId" UUID NOT NULL,
    "eventId" VARCHAR(64) NOT NULL,
    "startSource" "PumpSource" NOT NULL,
    "stopReason" "EventStopReason",
    "startedAt" TIMESTAMP(3) NOT NULL,
    "endedAt" TIMESTAMP(3),
    "durationSeconds" INTEGER,
    "litres" DOUBLE PRECISION,
    "soilMoistureStartPercent" DOUBLE PRECISION,
    "soilMoistureEndPercent" DOUBLE PRECISION,
    "temperatureStartC" DOUBLE PRECISION,
    "humidityStartPercent" DOUBLE PRECISION,
    "startThresholdPercent" INTEGER NOT NULL,
    "stopThresholdPercent" INTEGER NOT NULL,
    "samples" JSONB,
    "createdAt" TIMESTAMP(3) NOT NULL DEFAULT CURRENT_TIMESTAMP,

    CONSTRAINT "Event_pkey" PRIMARY KEY ("id")
);

-- CreateTable
CREATE TABLE "Alert" (
    "id" UUID NOT NULL DEFAULT gen_random_uuid(),
    "deviceId" UUID NOT NULL,
    "type" "AlertType" NOT NULL,
    "startedAt" TIMESTAMP(3) NOT NULL DEFAULT CURRENT_TIMESTAMP,
    "clearedAt" TIMESTAMP(3),
    "pushSentAt" TIMESTAMP(3),

    CONSTRAINT "Alert_pkey" PRIMARY KEY ("id")
);

-- CreateIndex
CREATE INDEX "Event_deviceId_startedAt_idx" ON "Event"("deviceId", "startedAt");

-- CreateIndex
CREATE UNIQUE INDEX "Event_deviceId_eventId_key" ON "Event"("deviceId", "eventId");

-- CreateIndex
CREATE INDEX "Alert_deviceId_type_clearedAt_idx" ON "Alert"("deviceId", "type", "clearedAt");

-- CreateIndex
CREATE INDEX "Alert_deviceId_startedAt_idx" ON "Alert"("deviceId", "startedAt");

-- AddForeignKey
ALTER TABLE "DeviceState" ADD CONSTRAINT "DeviceState_deviceId_fkey" FOREIGN KEY ("deviceId") REFERENCES "Device"("id") ON DELETE CASCADE ON UPDATE CASCADE;

-- AddForeignKey
ALTER TABLE "Event" ADD CONSTRAINT "Event_deviceId_fkey" FOREIGN KEY ("deviceId") REFERENCES "Device"("id") ON DELETE CASCADE ON UPDATE CASCADE;

-- AddForeignKey
ALTER TABLE "Alert" ADD CONSTRAINT "Alert_deviceId_fkey" FOREIGN KEY ("deviceId") REFERENCES "Device"("id") ON DELETE CASCADE ON UPDATE CASCADE;
