import { Card } from "@/components/ui/Card";
import { PageHeader } from "@/components/ui/PageHeader";
import { Stat } from "@/components/ui/Stat";
import { DetailHero } from "./DetailHero";
import { MoistureChart } from "./MoistureChart";

const THINGS_TO_CHECK = [
  "Is there enough water in the tank?",
  "Are the tubing and drip emitters blocked?",
  "The pump can run again after the cooldown ends at 6:35 AM.",
];

// Detail page for an alert (pump paused). All values are placeholders from Figma.
export const AlertDetail = () => {
  return (
    <>
      <PageHeader
        title="Pump paused"
        subtitle="Friday, November 27 · 6:05 AM"
        backHref="/history"
      />

      <DetailHero tone="amber" label="Runtime limit" pillText="Alert" value={8} unit="min">
        <Stat value={16.8} unit="L" label="Water used" />
        <Stat value={42} unit="%" label="Soil at stop" />
        <Stat value={30} unit="min" label="Cooldown" />
      </DetailHero>

      <MoistureChart
        curveSrc="/figma/moisture-curve-alert.svg"
        range="34% – 42%"
        pumpOn={35}
        pumpOff={55}
        times={["5:57", "6:01", "6:05"]}
      />

      <Card className="flex flex-col gap-2.5 px-4.5 py-4">
        <h2 className="text-card text-ink">What to check</h2>
        <ul className="flex flex-col gap-2.5">
          {THINGS_TO_CHECK.map((item) => (
            <li key={item} className="flex items-start gap-2.5 text-body text-ink">
              <span className="mt-1.5 size-2 shrink-0 rounded-full bg-amber" />
              {item}
            </li>
          ))}
        </ul>
      </Card>
    </>
  );
};
