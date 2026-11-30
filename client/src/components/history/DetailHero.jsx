import { Card } from "@/components/ui/Card";
import { Pill } from "@/components/ui/Pill";

// Top card on a History detail page: label, status pill, one big number,
// then a row of <Stat /> items passed as children.
//
// tone: lime  (watering, green glow)
//       amber (alert, orange glow)
const TONES = {
  lime: {
    pill: "lime",
    glow: "bg-[radial-gradient(170px_circle_at_94%_0%,rgb(111_203_46/0.34),transparent)]",
  },
  amber: {
    pill: "amber",
    glow: "bg-[radial-gradient(170px_circle_at_94%_0%,rgb(232_163_61/0.34),transparent)]",
  },
};

export const DetailHero = ({ tone = "lime", label, pillText, value, unit, children }) => {
  const styles = TONES[tone];

  return (
    <Card variant="hero" className="flex flex-col gap-1 px-6 pt-5 pb-4.5">
      <div className={`pointer-events-none absolute inset-0 ${styles.glow}`} />

      <div className="relative flex items-center justify-between">
        <p className="text-label text-slate">{label}</p>
        <Pill tone={styles.pill}>{pillText}</Pill>
      </div>

      <p className="relative flex items-baseline gap-1">
        <span className="text-total text-ink">{value}</span>
        <span className="text-title text-slate">{unit}</span>
      </p>

      <div className="relative my-1 h-px bg-line" />

      <div className="relative flex justify-between">{children}</div>
    </Card>
  );
};
