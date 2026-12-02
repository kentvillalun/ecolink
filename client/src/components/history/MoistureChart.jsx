import { Card } from "@/components/ui/Card";
import { formatTime } from "@/lib/formatDate";

const CHART_WIDTH = 314;
const CHART_HEIGHT = 100;
const LABEL_SPACE = 16; // px above the chart, room for the "Off" label

// The soil readings of one watering, from start to end: [{ t, value }]
// t is seconds since the watering started.
const getPoints = (watering) => {
  const points = (watering.samples ?? []).map((sample) => ({
    t: sample.t,
    value: sample.soilMoisturePercent,
  }));

  // Add the start and end readings so the line covers the whole watering
  points.unshift({ t: 0, value: watering.soilMoistureStartPercent });
  if (watering.durationSeconds !== null) {
    points.push({
      t: watering.durationSeconds,
      value: watering.soilMoistureEndPercent,
    });
  }

  return points.filter((point) => typeof point.value === "number");
};

// Soil moisture chart on a History detail page.
// watering: the watering object from /dashboard/history/:id
export const MoistureChart = ({ watering }) => {
  const points = getPoints(watering);
  const pumpOn = watering.startThresholdPercent;
  const pumpOff = watering.stopThresholdPercent;

  if (points.length < 2) {
    return (
      <Card className="flex flex-col gap-1 px-4.5 py-4">
        <h2 className="text-card text-ink">Soil moisture</h2>
        <p className="text-body text-slate">Not enough readings to draw a chart.</p>
      </Card>
    );
  }

  const values = points.map((point) => point.value);
  const lowest = Math.min(...values);
  const highest = Math.max(...values);

  // A little room above and below, so the lines never touch the edge
  const yMin = Math.min(lowest, pumpOn) - 5;
  const yMax = Math.max(highest, pumpOff) + 5;
  // The 1 stops a divide by zero for a watering with no duration
  const lastTime = Math.max(points[points.length - 1].t, 1);

  const getX = (t) => (t / lastTime) * CHART_WIDTH;
  const getY = (value) =>
    CHART_HEIGHT - ((value - yMin) / (yMax - yMin)) * CHART_HEIGHT;

  const line = points.map((point) => `${getX(point.t)},${getY(point.value)}`).join(" ");

  // Three time labels: start, middle, end
  const startedAtMs = new Date(watering.startedAt).getTime();
  const times = [0, lastTime / 2, lastTime].map((t) =>
    formatTime(startedAtMs + t * 1000),
  );

  return (
    <Card className="flex flex-col gap-2.5 px-4.5 pt-4 pb-3.5">
      <div className="flex items-center justify-between">
        <h2 className="text-card text-ink">Soil moisture</h2>
        <p className="text-row text-slate">
          {Math.round(lowest)}% – {Math.round(highest)}%
        </p>
      </div>

      <div className="relative pt-4">
        {/* The chart stretches to the card width, so strokes must not stretch with it */}
        <svg
          viewBox={`0 0 ${CHART_WIDTH} ${CHART_HEIGHT}`}
          preserveAspectRatio="none"
          aria-hidden="true"
          className="h-25 w-full overflow-visible"
        >
          {[pumpOn, pumpOff].map((threshold) => (
            <line
              key={threshold}
              x1={0}
              x2={CHART_WIDTH}
              y1={getY(threshold)}
              y2={getY(threshold)}
              className="stroke-muted"
              strokeDasharray="4 4"
              vectorEffect="non-scaling-stroke"
            />
          ))}
          <polyline
            points={line}
            fill="none"
            className="stroke-lime"
            strokeWidth={3}
            strokeLinecap="round"
            strokeLinejoin="round"
            vectorEffect="non-scaling-stroke"
          />
        </svg>

        {/* Labels for the dashed lines: "Off" above its line, "On" below its line */}
        <span
          className="absolute right-0 text-small text-slate"
          style={{ top: `${LABEL_SPACE + getY(pumpOff) - 18}px` }}
        >
          Off {pumpOff}%
        </span>
        <span
          className="absolute right-0 text-small text-slate"
          style={{ top: `${LABEL_SPACE + getY(pumpOn) + 2}px` }}
        >
          On {pumpOn}%
        </span>
      </div>

      <div className="flex justify-between text-small text-slate">
        {times.map((time, index) => (
          <span key={index}>{time}</span>
        ))}
      </div>
    </Card>
  );
};
