// Rounded status label, e.g. "Pump off", "Alert", "Live · updated 5s ago".
const TONES = {
  lime: "bg-lime text-ink", // Pump off, Reached 55%
  limeSoft: "bg-lime-soft text-ink", // Live status chip
  amber: "bg-amber text-ink", // Paused, Alert (detail hero)
  amberSoft: "bg-amber-soft text-amber-text", // Alert on History rows
  gray: "bg-chip-gray text-slate", // Offline, Unknown
  glass: "bg-white/14 text-white", // "Last 7 days" on the dark card
};

// Optional small dot in front of the text.
const DOTS = {
  lime: "bg-lime",
  muted: "bg-muted",
};

// size: sm (12px, inside cards) | md (13px, status chip in the Overview header)
export const Pill = ({ tone = "lime", dot, size = "sm", children }) => {
  const textSize = size === "md" ? "text-caption" : "text-small";

  return (
    <span
      className={`inline-flex shrink-0 items-center gap-2 rounded-full px-3 py-1.25 whitespace-nowrap ${textSize} ${TONES[tone]}`}
    >
      {dot && <span className={`size-2 rounded-full ${DOTS[dot]}`} />}
      {children}
    </span>
  );
};
