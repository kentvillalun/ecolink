import { Card } from "@/components/ui/Card";
import { PageHeader } from "@/components/ui/PageHeader";
import { Stat } from "@/components/ui/Stat";
import { DetailHero } from "./DetailHero";
import { MoistureChart } from "./MoistureChart";

// Detail page for a watering. All values are placeholders from Figma.
export const WateringDetail = () => {
  return (
    <>
      <PageHeader
        title="Watering"
        subtitle="Friday, November 27 · 9:40 AM"
        backHref="/history"
      />

      <DetailHero tone="lime" label="Water used" pillText="Reached 55%" value={12.4} unit="L">
        <Stat value={6} unit="min" label="Duration" />
        <Stat value={2.1} unit="L/min" label="Average flow" />
        <Stat value="9:40" unit="AM" label="Started" />
      </DetailHero>

      <MoistureChart
        curveSrc="/figma/moisture-curve-watering.svg"
        range="33% – 55%"
        pumpOn={35}
        pumpOff={55}
        times={["9:40", "9:43", "9:46"]}
      />

      {/* Why it started and stopped */}
      <Card>
        <ul className="divide-y divide-line">
          <li className="flex items-center gap-3.5 px-4.5 py-3">
            <div className="w-16.5 shrink-0">
              <p className="text-label text-slate">Started</p>
              <p className="text-card text-ink">9:40 AM</p>
            </div>
            <p className="text-body text-ink">Soil dropped to 33%, below the 35% on mark.</p>
          </li>
          <li className="flex items-center gap-3.5 px-4.5 py-3">
            <div className="w-16.5 shrink-0">
              <p className="text-label text-slate">Stopped</p>
              <p className="text-card text-ink">9:46 AM</p>
            </div>
            <p className="text-body text-ink">Soil reached 55%, the off mark.</p>
          </li>
        </ul>
      </Card>

      <div className="grid grid-cols-2 gap-3">
        <Card className="px-4.5 py-3.5">
          <Stat size="md" labelOnTop label="Temperature at start" value={29} unit="°C" />
        </Card>
        <Card className="px-4.5 py-3.5">
          <Stat size="md" labelOnTop label="Humidity at start" value={68} unit="%" />
        </Card>
      </div>
    </>
  );
};
