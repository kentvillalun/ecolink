import { Card } from "@/components/ui/Card";
import { PageHeader } from "@/components/ui/PageHeader";
import { Stat } from "@/components/ui/Stat";
import { formatDate, formatTime } from "@/lib/formatDate";
import { splitDuration } from "@/lib/formatDuration";
import { DetailHero } from "./DetailHero";
import { MoistureChart } from "./MoistureChart";

const ALERT_INFO = {
  PUMP_PAUSED: {
    title: "Pump paused",
    checks: [
      "Is there enough water in the tank?",
      "Are the tubing and drip emitters blocked?",
    ],
  },
  SENSOR_PROBLEM: {
    title: "Sensor problem",
    checks: [
      "Is the soil moisture sensor wire loose or unplugged?",
      "Is the temperature and humidity sensor connected?",
      "This alert clears on its own once the readings look normal.",
    ],
  },
  DEVICE_OFFLINE: {
    title: "Device offline",
    checks: [
      "Is the device plugged in and powered on?",
      "Is the Wi-Fi router on and in range?",
      "This alert clears once the device sends data again.",
    ],
  },
};

// Detail page for an alert.
// alert: the object from /dashboard/history/:id
export const AlertDetail = ({ alert }) => {
  const info = ALERT_INFO[alert.type];
  const { watering } = alert;
  const checks = [...info.checks];

  // Only a pause that came from a watering can say when the pump runs again
  if (watering?.endedAt) {
    const cooldownEnds = new Date(watering.endedAt).getTime() + alert.cooldownSeconds * 1000;
    checks.push(`The pump can run again after the cooldown ends at ${formatTime(cooldownEnds)}.`);
  }

  let hero = null;
  if (watering) {
    const duration = splitDuration(watering.durationSeconds);
    const cooldown = splitDuration(alert.cooldownSeconds);
    const soilAtStop =
      watering.soilMoistureEndPercent === null
        ? "--"
        : Math.round(watering.soilMoistureEndPercent);

    hero = (
      <DetailHero
        tone="amber"
        label="Runtime limit"
        pillText="Alert"
        value={duration.value}
        unit={duration.unit}
      >
        <Stat value={watering.litres ?? "--"} unit="L" label="Water used" />
        <Stat value={soilAtStop} unit="%" label="Soil at stop" />
        <Stat value={cooldown.value} unit={cooldown.unit} label="Cooldown" />
      </DetailHero>
    );
  }

  return (
    <>
      <PageHeader
        title={info.title}
        subtitle={`${formatDate(alert.startedAt)} · ${formatTime(alert.startedAt)}`}
        backHref="/history"
      />

      {hero}
      {watering && <MoistureChart watering={watering} />}

      <Card className="flex flex-col gap-2.5 px-4.5 py-4">
        <h2 className="text-card text-ink">What to check</h2>
        <ul className="flex flex-col gap-2.5">
          {checks.map((item) => (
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
