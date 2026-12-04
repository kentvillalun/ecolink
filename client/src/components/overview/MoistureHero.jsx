import Image from "next/image";
import { Card } from "@/components/ui/Card";
import { Pill } from "@/components/ui/Pill";
import { Stat } from "@/components/ui/Stat";
import { MoistureTrack } from "@/components/ui/MoistureTrack";

// Looks for each Figma state of the big "Field 1" card.
// Only the styling changes here; the text comes in as props.
const STATUS_STYLES = {
  live: { card: "dark", pill: "lime", message: "text-white/75" },
  phoneOffline: { card: "dark", pill: "lime", message: "text-white/75" },
  paused: { card: "dark", pill: "amber", message: "text-amber" },
  deviceOffline: { card: "offline", pill: "gray", message: "text-slate" },
};

// status: "live" | "phoneOffline" | "paused" | "deviceOffline"
export const MoistureHero = ({
  status = "live",
  fieldName,
  moisture,
  pumpOn,
  pumpOff,
  pillText,
  message,
  temperature,
  humidity,
  waterToday,
}) => {
  const styles = STATUS_STYLES[status];
  const isGrey = styles.card === "offline";

  // Text colors switch between the dark card and the grey card
  const tone = isGrey ? "light" : "dark";
  const titleColor = isGrey ? "text-ink" : "text-white";
  const subColor = isGrey ? "text-slate" : "text-white/70";
  const numberColor = isGrey ? "text-ink/70" : "text-white";
  const dividerColor = isGrey ? "bg-ink/10" : "bg-white/16";

  return (
    <Card variant={styles.card} className="flex flex-col p-6">
      {!isGrey && (
        <Image
          src="/figma/glow-hero.svg"
          alt=""
          width={360}
          height={360}
          className="pointer-events-none absolute -top-40 -right-32.5"
        />
      )}

      {/* Field name + pump status */}
      <div className="relative flex items-center justify-between">
        <div className="flex flex-col gap-0.5">
          <h2 className={`text-title ${titleColor}`}>{fieldName}</h2>
          <p className={`text-label ${subColor}`}>Soil moisture</p>
        </div>
        <Pill tone={styles.pill}>{pillText}</Pill>
      </div>

      {/* Big moisture number */}
      <p className={`relative mt-1.5 flex items-baseline gap-1 ${numberColor}`}>
        <span className="text-hero">{(moisture).toFixed(2)}</span>
        <span className="text-metric opacity-75">%</span>
      </p>
      <p className={`relative text-body ${styles.message}`}>{message}</p>

      <div className="relative mt-3.5">
        <MoistureTrack
          value={moisture}
          on={pumpOn}
          off={pumpOff}
          tone={isGrey ? "offline" : "dark"}
        />
      </div>

      <div className={`relative mt-2.5 mb-4 h-px ${dividerColor}`} />

      {/* Temperature, humidity, water today */}
      <div className="relative grid grid-cols-3">
        <Stat size="md" tone={tone} labelOnTop label="Temperature" value={temperature} unit="°C" />
        <div className={`border-l pl-4 ${isGrey ? "border-ink/10" : "border-white/16"}`}>
          <Stat size="md" tone={tone} labelOnTop label="Humidity" value={humidity} unit="%" />
        </div>
        <div className={`border-l pl-4 ${isGrey ? "border-ink/10" : "border-white/16"}`}>
          <Stat size="md" tone={tone} labelOnTop label="Water today" value={waterToday} unit="L" />
        </div>
      </div>
    </Card>
  );
};
