// "2026-12-03T01:40:00.000Z" -> "9:40 AM"
export const formatTime = (isoString) =>
  new Date(isoString).toLocaleTimeString("en-US", {
    hour: "numeric",
    minute: "2-digit",
  });

// "2026-12-03T01:40:00.000Z" -> "Thursday, December 3"
export const formatDate = (isoString) =>
  new Date(isoString).toLocaleDateString("en-US", {
    weekday: "long",
    month: "long",
    day: "numeric",
  });

// The server groups History by day with a key like "2026-12-03".
// "T00:00:00" makes the browser read it as a local date, not UTC.
// options: { weekday: "long" } -> "Thursday", { weekday: "narrow" } -> "T",
//          { month: "long", day: "numeric", year: "numeric" } -> "December 3, 2026"
export const formatDayKey = (dayKey, options) =>
  new Date(`${dayKey}T00:00:00`).toLocaleDateString("en-US", options);
