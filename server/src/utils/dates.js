// "Today" means the farmer's local day, not the server's UTC day.
export const TIMEZONE = process.env.APP_TIMEZONE || "Asia/Manila";

export const DAY_MS = 24 * 60 * 60 * 1000;

// Turns a date into its local day as "2026-12-03" (the en-CA format sorts well)
const dayFormatter = new Intl.DateTimeFormat("en-CA", {
  timeZone: TIMEZONE,
  year: "numeric",
  month: "2-digit",
  day: "2-digit",
});

export const dayKey = (date) => dayFormatter.format(date);

// "2026-12-03" plus -1 gives "2026-12-02". Plain calendar math, so it is
// the same in any timezone.
export const addDays = (key, amount) => {
  const date = new Date(`${key}T00:00:00Z`);
  date.setUTCDate(date.getUTCDate() + amount);
  return date.toISOString().slice(0, 10);
};
