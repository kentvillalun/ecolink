import { AppScreen } from "@/components/layout/AppScreen";
import { PageHeader } from "@/components/ui/PageHeader";
import { WaterUsedCard } from "@/components/history/WaterUsedCard";
import { FilterChip } from "@/components/history/FilterChip";
import { TimelineDay } from "@/components/history/TimelineDay";
import { HistoryRow } from "@/components/history/HistoryRow";

// UI scaffold only. All values below are placeholders from the Figma file.
const LAST_7_DAYS = [
  { label: "S", height: 44 },
  { label: "S", height: 3 },
  { label: "M", height: 32 },
  { label: "T", height: 28 },
  { label: "W", height: 25 },
  { label: "T", height: 33 },
  { label: "F", height: 27, isToday: true },
];

export default function HistoryPage() {
  return (
    <AppScreen activeTab="history" className="gap-4">
      <PageHeader title="History" />

      {/* Desktop: summary + filters on the left, timeline on the right */}
      <div className="grid gap-4 lg:grid-cols-2 lg:items-start lg:gap-6">
        <div className="flex flex-col gap-4">
          <WaterUsedCard
            total={86.4}
            days={LAST_7_DAYS}
            waterings={7}
            pumpMinutes={46}
            alerts={1}
          />

          <div className="flex gap-2">
            <FilterChip selected>All</FilterChip>
            <FilterChip>Waterings</FilterChip>
            <FilterChip>Alerts</FilterChip>
          </div>
        </div>

        <div className="flex flex-col gap-4">
          <TimelineDay title="Today" date="November 27, 2026" total="12.4 L">
            <HistoryRow
              href="/history/1"
              kind="watering"
              time="9:40 AM"
              title="Watering"
              detail="Soil dropped to 33% · 6 min"
              litres={12.4}
            />
            <HistoryRow
              href="/history/2"
              kind="alert"
              time="6:05 AM"
              title="Pump paused"
              detail="Runtime limit reached"
            />
          </TimelineDay>

          <TimelineDay title="Yesterday" date="November 26, 2026" total="15.1 L">
            <HistoryRow
              href="/history/3"
              kind="watering"
              time="5:30 PM"
              title="Watering"
              detail="Soil dropped to 34% · 7 min"
              litres={15.1}
            />
          </TimelineDay>
        </div>
      </div>
    </AppScreen>
  );
}
