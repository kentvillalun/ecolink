import { Card } from "@/components/ui/Card";
import { PageHeader } from "@/components/ui/PageHeader";
import { Stat } from "@/components/ui/Stat";
import { formatDate, formatTime } from "@/lib/formatDate";
import { splitDuration } from "@/lib/formatDuration";
import { DetailHero } from "./DetailHero";
import { MoistureChart } from "./MoistureChart";

// The status pill on the hero, and its colour
const getPill = (watering) => {
  const { stopReason, startSource, stopThresholdPercent } = watering;

  if (stopReason === "TARGET_REACHED") {
    return {
      tone: "lime",
      text: startSource === "MANUAL" ? "Finished" : `Reached ${stopThresholdPercent}%`,
    };
  }
  if (stopReason === "MANUAL_STOP") return { tone: "lime", text: "Stopped by you" };
  if (stopReason === "RUNTIME_LIMIT") return { tone: "amber", text: "Runtime limit" };
  if (stopReason === "SENSOR_FAULT") return { tone: "amber", text: "Sensor problem" };

  return { tone: "amber", text: "Interrupted" };
};

const getStartText = (watering) => {
  if (watering.startSource === "MANUAL") return "You pressed Water now.";

  const soil = Math.round(watering.soilMoistureStartPercent);

  return `Soil dropped to ${soil}%, below the ${watering.startThresholdPercent}% on mark.`;
};

const getStopText = (watering) => {
  const { stopReason, startSource, stopThresholdPercent } = watering;

  if (stopReason === "TARGET_REACHED") {
    return startSource === "MANUAL"
      ? "The timed run finished."
      : `Soil reached the ${stopThresholdPercent}% off mark.`;
  }
  if (stopReason === "MANUAL_STOP") return "You stopped the pump.";
  if (stopReason === "RUNTIME_LIMIT") return "The runtime limit was reached.";
  if (stopReason === "SENSOR_FAULT") {
    return "A sensor sent bad readings, so the pump was stopped.";
  }

  return "The device lost power, so this watering has no end time.";
};

// Detail page for a watering.
// watering: the object from /dashboard/history/:id
export const WateringDetail = ({ watering }) => {
  const pill = getPill(watering);
  const duration =
    watering.durationSeconds === null
      ? { value: "--" }
      : splitDuration(watering.durationSeconds);
  // "9:40 AM" -> "9:40" and "AM"
  const [startTime, startPeriod] = formatTime(watering.startedAt).split(/\s/);

  return (
    <>
      <PageHeader
        title="Watering"
        subtitle={`${formatDate(watering.startedAt)} · ${formatTime(watering.startedAt)}`}
        backHref="/history"
      />

      <DetailHero
        tone={pill.tone}
        label="Water used"
        pillText={pill.text}
        value={watering.litres ?? "--"}
        unit="L"
      >
        <Stat value={duration.value} unit={duration.unit} label="Duration" />
        <Stat value={watering.averageFlowLpm ?? "--"} unit="L/min" label="Average flow" />
        <Stat value={startTime} unit={startPeriod} label="Started" />
      </DetailHero>

      <MoistureChart watering={watering} />

      {/* Why it started and stopped */}
      <Card>
        <ul className="divide-y divide-line">
          <li className="flex items-center gap-3.5 px-4.5 py-3">
            <div className="w-16.5 shrink-0">
              <p className="text-label text-slate">Started</p>
              <p className="text-card text-ink">{formatTime(watering.startedAt)}</p>
            </div>
            <p className="text-body text-ink">{getStartText(watering)}</p>
          </li>
          <li className="flex items-center gap-3.5 px-4.5 py-3">
            <div className="w-16.5 shrink-0">
              <p className="text-label text-slate">Stopped</p>
              <p className="text-card text-ink">
                {watering.endedAt ? formatTime(watering.endedAt) : "--"}
              </p>
            </div>
            <p className="text-body text-ink">{getStopText(watering)}</p>
          </li>
        </ul>
      </Card>

      <div className="grid grid-cols-2 gap-3">
        <Card className="px-4.5 py-3.5">
          <Stat
            size="md"
            labelOnTop
            label="Temperature at start"
            value={watering.temperatureStartC ?? "--"}
            unit="°C"
          />
        </Card>
        <Card className="px-4.5 py-3.5">
          <Stat
            size="md"
            labelOnTop
            label="Humidity at start"
            value={watering.humidityStartPercent ?? "--"}
            unit="%"
          />
        </Card>
      </div>
    </>
  );
};
