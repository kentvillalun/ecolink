import Image from "next/image";
import { Card } from "@/components/ui/Card";

// Soil moisture chart on a History detail page.
// For the scaffold the curve is a static image exported from Figma
// (public/figma/moisture-curve-*.svg). Swap it for a real chart later.
//
// times: three labels under the chart, e.g. ["9:40", "9:43", "9:46"]
export const MoistureChart = ({ curveSrc, range, pumpOn, pumpOff, times }) => {
  return (
    <Card className="flex flex-col gap-2.5 px-4.5 pt-4 pb-3.5">
      <div className="flex items-center justify-between">
        <h2 className="text-card text-ink">Soil moisture</h2>
        <p className="text-row text-slate">{range}</p>
      </div>

      <div className="relative pt-4">
        <Image src={curveSrc} alt="" width={314} height={100} className="h-25 w-full" />

        {/* Labels for the dashed on/off lines */}
        <span className="absolute top-3 right-0 text-small text-slate">Off {pumpOff}%</span>
        <span className="absolute top-20.5 right-0 text-small text-slate">On {pumpOn}%</span>
      </div>

      <div className="flex justify-between text-small text-slate">
        {times.map((time) => (
          <span key={time}>{time}</span>
        ))}
      </div>
    </Card>
  );
};
