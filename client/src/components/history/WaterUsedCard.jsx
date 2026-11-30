import Image from "next/image";
import { ChevronDownIcon } from "@heroicons/react/24/solid";
import { Card } from "@/components/ui/Card";
import { Pill } from "@/components/ui/Pill";
import { Stat } from "@/components/ui/Stat";

// Dark summary card at the top of History: total litres, a small bar
// for each day, and three stats underneath.
//
// days: [{ label: "S", height: 44, isToday: false }, ...]
//       height is the bar height in px (max 44).
export const WaterUsedCard = ({ total, days, waterings, pumpMinutes, alerts }) => {
  return (
    <Card variant="dark" className="flex flex-col gap-1 px-6 py-4.5">
      <Image
        src="/figma/glow-history.svg"
        alt=""
        width={310}
        height={310}
        className="pointer-events-none absolute -top-32.5 -right-30"
      />

      <div className="relative flex items-center justify-between">
        <p className="text-label text-white/70">Water used</p>
        <Pill tone="glass">
          Last 7 days
          <ChevronDownIcon className="-ml-1 size-3.5" />
        </Pill>
      </div>

      {/* Total + daily bars */}
      <div className="relative flex items-end justify-between">
        <p className="flex items-baseline gap-1">
          <span className="text-total text-white">{total}</span>
          <span className="text-wordmark text-white/80">L</span>
        </p>

        <ul className="flex items-end gap-1.5">
          {days.map((day, index) => (
            <li key={index} className="flex flex-col items-center gap-1">
              <span
                className={`w-3 rounded-sm ${day.isToday ? "bg-lime" : "bg-white/32"}`}
                style={{ height: `${day.height}px` }}
              />
              <span className={`text-tiny ${day.isToday ? "text-white/90" : "text-white/50"}`}>
                {day.label}
              </span>
            </li>
          ))}
        </ul>
      </div>

      <div className="relative my-1 h-px bg-white/12" />

      <div className="relative flex justify-between">
        <Stat tone="dark" value={waterings} label="Waterings" />
        <Stat tone="dark" value={pumpMinutes} unit="min" label="Pump time" />
        <Stat tone="dark" value={alerts} label="Alert" />
      </div>
    </Card>
  );
};
