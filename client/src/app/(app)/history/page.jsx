"use client";

import { useState } from "react";
import Skeleton from "react-loading-skeleton";
import "react-loading-skeleton/dist/skeleton.css";
import { AppScreen } from "@/components/layout/AppScreen";
import { ErrorState } from "@/components/ui/ErrorState";
import { PageHeader } from "@/components/ui/PageHeader";
import { WaterUsedCard } from "@/components/history/WaterUsedCard";
import { FilterChip } from "@/components/history/FilterChip";
import { TimelineDay } from "@/components/history/TimelineDay";
import { HistoryRow } from "@/components/history/HistoryRow";
import { useFetch } from "@/hooks/useFetch";
import { formatDayKey, formatTime } from "@/lib/formatDate";
import { formatDuration } from "@/lib/formatDuration";

const BAR_MAX_HEIGHT = 44; // px, the tallest bar
const BAR_MIN_HEIGHT = 3; // px, so an empty day still shows a stub
const MAX_BARS = 7;

const FILTERS = [
  { value: "all", label: "All" },
  { value: "watering", label: "Waterings" },
  { value: "alert", label: "Alerts" },
];

const ALERT_TEXT = {
  PUMP_PAUSED: { title: "Pump paused", detail: "Runtime limit reached" },
  SENSOR_PROBLEM: { title: "Sensor problem", detail: "A sensor sent bad readings" },
  DEVICE_OFFLINE: { title: "Device offline", detail: "No data from the device" },
};

const getWateringDetail = (item) => {
  // A power cut: the ESP32 could not record how it ended
  if (item.durationSeconds === null) return "Stopped unexpectedly";

  const duration = formatDuration(item.durationSeconds);

  if (item.startSource === "MANUAL") return `Started by you · ${duration}`;

  return `Soil dropped to ${Math.round(item.soilMoistureStartPercent)}% · ${duration}`;
};

// The last few days as small bars, oldest first. The tallest day fills the height.
const getBars = (days) => {
  const lastDays = days.slice(0, MAX_BARS).reverse();
  // The 1 stops a divide by zero when no water was used
  const maxLitres = Math.max(...lastDays.map((day) => day.litres), 1);

  return lastDays.map((day) => ({
    label: formatDayKey(day.date, { weekday: "narrow" }),
    height: Math.max(
      BAR_MIN_HEIGHT,
      Math.round((day.litres / maxLitres) * BAR_MAX_HEIGHT),
    ),
    isToday: day.date === days[0].date,
  }));
};

// days is newest first, so the first one is today
const getDayTitle = (date, days) => {
  if (date === days[0].date) return "Today";
  if (date === days[1]?.date) return "Yesterday";

  return formatDayKey(date, { weekday: "long" });
};

export default function HistoryPage() {
  const [range, setRange] = useState("7d");
  const [filter, setFilter] = useState("all");
  const [refetchCount, setRefetchCount] = useState(0);
  const { data, isError } = useFetch({
    url: `/dashboard/history?range=${range}`,
    refetchCount,
  });

  const handleRetry = () => setRefetchCount((count) => count + 1);

  // Days with nothing to show (after the filter) are left out of the timeline
  const visibleDays = data
    ? data.days
        .map((day) => ({
          ...day,
          items: day.items.filter(
            (item) => filter === "all" || item.kind === filter,
          ),
        }))
        .filter((day) => day.items.length > 0)
    : [];

  // The first load failed, so there is nothing to show yet
  const isFirstLoadFailed = data === null && isError;

  return (
    <AppScreen activeTab="history" className="gap-4">
      <PageHeader title="History" />

      {isFirstLoadFailed ? (
        <ErrorState message="We couldn't load your history." onRetry={handleRetry} />
      ) : (
        <>
        {/* Desktop: summary + filters on the left, timeline on the right */}
        <div className="grid gap-4 lg:grid-cols-2 lg:items-start lg:gap-6">
          <div className="flex flex-col gap-4">
            {data ? (
              <WaterUsedCard
                total={data.totals.litres}
                days={getBars(data.days)}
                waterings={data.totals.waterings}
                pumpMinutes={Math.round(data.totals.pumpSeconds / 60)}
                alerts={data.totals.alerts}
                range={range}
                onRangeChange={setRange}
              />
            ) : (
              <Skeleton height={200} borderRadius={36} />
            )}

            <div className="flex gap-2">
              {FILTERS.map((option) => (
                <FilterChip
                  key={option.value}
                  selected={filter === option.value}
                  onClick={() => setFilter(option.value)}
                >
                  {option.label}
                </FilterChip>
              ))}
            </div>

          </div>

          <div className="flex flex-col gap-4">
            {data ? (
              visibleDays.map((day) => (
                <TimelineDay
                  key={day.date}
                  title={getDayTitle(day.date, data.days)}
                  date={formatDayKey(day.date, {
                    month: "long",
                    day: "numeric",
                    year: "numeric",
                  })}
                  total={`${day.litres} L`}
                >
                  {day.items.map((item) =>
                    item.kind === "watering" ? (
                      <HistoryRow
                        key={item.id}
                        href={`/history/${item.id}`}
                        kind="watering"
                        time={formatTime(item.time)}
                        title="Watering"
                        detail={getWateringDetail(item)}
                        litres={item.litres ?? "--"}
                      />
                    ) : (
                      <HistoryRow
                        key={item.id}
                        href={`/history/${item.id}`}
                        kind="alert"
                        time={formatTime(item.time)}
                        title={ALERT_TEXT[item.type].title}
                        detail={ALERT_TEXT[item.type].detail}
                      />
                    ),
                  )}
                </TimelineDay>
              ))
            ) : (
              // Same shape as a TimelineDay: title, date, litres, then the rows card
              <div className="flex flex-col gap-2.5">
                <div className="flex items-center justify-between">
                  <div>
                    <Skeleton width={90} height={22} />
                    <Skeleton width={130} height={14} />
                  </div>
                  <Skeleton width={50} height={18} />
                </div>
                {/* ml-5.5 matches the rows card in TimelineDay */}
                <div className="ml-5.5">
                  <Skeleton height={140} borderRadius={28} />
                </div>
              </div>
            )}

            {data && visibleDays.length === 0 && (
              <p className="text-body text-slate">Nothing here yet.</p>
            )}
          </div>
        </div>
        </>
      )}
    </AppScreen>
  );
}
