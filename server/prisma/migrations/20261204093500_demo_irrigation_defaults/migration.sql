-- Shorter watering times: auto max 10s, manual run 5s, cooldown 60s.
ALTER TABLE "Device" ALTER COLUMN "runtimeLimitSeconds" SET DEFAULT 10,
ALTER COLUMN "cooldownSeconds" SET DEFAULT 60,
ALTER COLUMN "manualRunSeconds" SET DEFAULT 5;

-- Existing devices too, otherwise the server keeps sending the old values.
UPDATE "Device" SET "runtimeLimitSeconds" = 10, "cooldownSeconds" = 60, "manualRunSeconds" = 5;
