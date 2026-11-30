import Link from "next/link";
import { Pill } from "@/components/ui/Pill";

// One event in a TimelineDay, links to its detail page.
// kind: "watering" (green dot, litres on the right)
//       "alert"    (amber dot, Alert pill on the right)
export const HistoryRow = ({ href, kind, time, title, detail, litres }) => {
  const isAlert = kind === "alert";

  return (
    <li className="relative">
      {/* Coloured dot, sits outside the card on the left */}
      <span
        className={`absolute top-1/2 -left-5.5 size-3 -translate-y-1/2 rounded-full ${isAlert ? "bg-amber" : "bg-lime"}`}
      />

      <Link href={href} className="flex items-center gap-3 px-4.5 py-3.5">
        <div className="flex-1">
          <p className="flex items-baseline gap-2">
            <span className="text-card text-ink">{time}</span>
            <span className={`text-caption ${isAlert ? "text-amber-text" : "text-slate"}`}>
              {title}
            </span>
          </p>
          <p className="text-caption text-slate">{detail}</p>
        </div>

        {isAlert ? (
          <Pill tone="amberSoft">Alert</Pill>
        ) : (
          <p className="flex items-baseline gap-0.75">
            <span className="text-amount text-ink">{litres}</span>
            <span className="text-caption text-slate">L</span>
          </p>
        )}
      </Link>
    </li>
  );
};
