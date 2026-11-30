// Horizontal bar showing soil moisture, with the pump "on" and "off" marks.
// value, on, off are percentages (0-100).
//
// tone: dark    (on the dark Overview card)
//       offline (on the grey device-offline card)
//       light   (on white cards, e.g. How EcoLink works)
const TONES = {
  dark: {
    track: "h-3.5 bg-white/18",
    fill: "bg-lime",
    mark: "h-5.5 -top-1 bg-white",
    label: "text-small text-white/75",
  },
  offline: {
    track: "h-3.5 bg-slate/20",
    fill: "bg-slate/40",
    mark: "h-5.5 -top-1 bg-slate",
    label: "text-small text-slate",
  },
  light: {
    track: "h-3 bg-track",
    fill: "bg-lime",
    mark: "h-5 -top-1 bg-ink",
    label: "text-small text-slate",
  },
};

export const MoistureTrack = ({ value, on, off, tone = "dark" }) => {
  const styles = TONES[tone];
  const onLabel = tone === "light" ? `On at ${on}%` : `pump on ${on}%`;
  const offLabel = tone === "light" ? `Off at ${off}%` : `off ${off}%`;

  return (
    <div className="relative pb-6">
      {/* Track and fill */}
      <div className={`relative w-full rounded-full ${styles.track}`}>
        <div
          className={`h-full rounded-full ${styles.fill}`}
          style={{ width: `${value}%` }}
        />

        {/* On / off marks */}
        <span
          className={`absolute w-0.75 -translate-x-1/2 rounded-xs ${styles.mark}`}
          style={{ left: `${on}%` }}
        />
        <span
          className={`absolute w-0.75 -translate-x-1/2 rounded-xs ${styles.mark}`}
          style={{ left: `${off}%` }}
        />
      </div>

      {/* Labels, centred under each mark */}
      <span
        className={`absolute bottom-0 -translate-x-1/2 whitespace-nowrap ${styles.label}`}
        style={{ left: `${on}%` }}
      >
        {onLabel}
      </span>
      <span
        className={`absolute bottom-0 -translate-x-1/2 whitespace-nowrap ${styles.label}`}
        style={{ left: `${off}%` }}
      >
        {offLabel}
      </span>
    </div>
  );
};
