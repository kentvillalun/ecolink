// A number with its unit and a label, e.g.
//   6 min        <- value + unit
//   Duration     <- label
//
// size:        sm (20px, stat rows) | md (24px, hero/tiles) | lg (30px, Overview small cards)
// tone:        light (on white cards) | dark (on the dark card)
// labelOnTop:  put the label above the number instead of below
// accentUnit:  lime unit text, e.g. "L/min" on Flow rate
const VALUE_SIZES = {
  sm: "text-stat",
  md: "text-title",
  lg: "text-metric",
};

const TONES = {
  light: { value: "text-ink", unit: "text-slate", label: "text-slate" },
  dark: { value: "text-white", unit: "text-white/75", label: "text-white/65" },
};

export const Stat = ({
  value,
  unit,
  label,
  size = "sm",
  tone = "light",
  labelOnTop = false,
  accentUnit = false,
}) => {
  const colors = TONES[tone];
  const unitClass = size === "lg" ? "text-row" : "text-caption";
  const unitColor = accentUnit ? "text-lime-text" : colors.unit;

  const labelEl = <p className={`text-small ${colors.label}`}>{label}</p>;

  return (
    <div className="flex flex-col gap-0.5">
      {labelOnTop && labelEl}

      <p className="flex items-baseline gap-1">
        <span className={`${VALUE_SIZES[size]} ${colors.value}`}>{value}</span>
        {unit && <span className={`${unitClass} ${unitColor}`}>{unit}</span>}
      </p>

      {!labelOnTop && labelEl}
    </div>
  );
};
