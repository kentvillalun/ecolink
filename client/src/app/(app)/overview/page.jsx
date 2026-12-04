"use client";

import { useEffect, useRef, useState } from "react";
import Image from "next/image";
import Link from "next/link";
import { ArrowRightIcon } from "@heroicons/react/24/solid";
import Skeleton from "react-loading-skeleton";
import "react-loading-skeleton/dist/skeleton.css";
import { AppScreen } from "@/components/layout/AppScreen";
import { Card } from "@/components/ui/Card";
import { ErrorState } from "@/components/ui/ErrorState";
import { Pill } from "@/components/ui/Pill";
import { Stat } from "@/components/ui/Stat";
import { Toast } from "@/components/ui/Toast";
import { MoistureHero } from "@/components/overview/MoistureHero";
import { useFetch } from "@/hooks/useFetch";
import { API_BASE_URL } from "@/lib/config";
import { formatDate, formatTime } from "@/lib/formatDate";

const REFRESH_SECONDS = 5;
// The server drops an unused "Water now" request after 45 seconds
const REQUEST_WAIT_SECONDS = 45;

// Decides which Home state to show, and the words that go with it.
// Four outcomes, so it is a function with if blocks and not a chain of ternaries.
const getHeroState = (data, isError) => {
  const { device, state, alerts, resumesAt } = data;
  const isRunning = state?.pumpState === "RUNNING";
  const pumpText = isRunning ? "Pump on" : "Pump off";

  // The last request failed, so we are showing saved data
  if (isError) {
    return {
      status: "phoneOffline",
      headerText: "Offline",
      pillText: pumpText,
      message: `You're offline. Saved at ${formatTime(data.serverTime)}.`,
    };
  }

  if (!device.online) {
    return {
      status: "deviceOffline",
      headerText: "Device offline",
      pillText: "Unknown",
      message: device.lastSeenAt
        ? `No data since ${formatTime(device.lastSeenAt)}. Check the device.`
        : "The device has not sent any data yet.",
    };
  }

  const secondsAgo = Math.round(
    (new Date(data.serverTime) - new Date(device.lastSeenAt)) / 1000,
  );
  const headerText = `Live · updated ${secondsAgo}s ago`;

  const isPaused = alerts.some((alert) => alert.type === "PUMP_PAUSED");

  if (isPaused) {
    return {
      status: "paused",
      headerText,
      pillText: "Paused",
      message: resumesAt
        ? `Runtime limit reached. Resumes ${formatTime(resumesAt)}.`
        : "Runtime limit reached.",
    };
  }

  return {
    status: "live",
    headerText,
    pillText: pumpText,
    message: isRunning ? "The pump is watering now." : "The pump is resting.",
  };
};

// Whether "Water now" can be pressed, and the small text beside it
const getWaterNowState = (hero, isRunning, isSending, isWaiting) => {
  if (hero.status === "phoneOffline") {
    return { disabled: true, helper: "No connection" };
  }
  if (hero.status === "deviceOffline") {
    return { disabled: true, helper: "The device is offline" };
  }
  if (isRunning) {
    return { disabled: true, helper: "The pump is on" };
  }
  if (isSending || isWaiting) {
    return { disabled: true, helper: "Waiting for the device..." };
  }

  return { disabled: false, helper: "Waters for 30 seconds" };
};

export default function OverviewPage() {
  const [refetchCount, setRefetchCount] = useState(0);
  const [isSending, setIsSending] = useState(false);
  // The request went through, but the device has not started the pump yet
  const [isWaiting, setIsWaiting] = useState(false);
  const [toast, setToast] = useState({
    open: false,
    message: "",
    type: "success",
  });
  const toastTimer = useRef(null);
  const { data, isError } = useFetch({
    url: "/dashboard/overview",
    refetchCount,
  });

  // Fetch again every few seconds. The cleanup stops the timer when
  // the farmer leaves this page.
  useEffect(() => {
    const timer = setInterval(() => {
      setRefetchCount((count) => count + 1);
    }, REFRESH_SECONDS * 1000);

    return () => clearInterval(timer);
  }, []);

  // data is null until the first fetch works. The page always renders, and
  // each part shows a skeleton where its data will go.
  const hero = data ? getHeroState(data, isError) : null;
  const isLive = hero?.status === "live" || hero?.status === "paused";
  const isRunning = data?.state?.pumpState === "RUNNING";
  const waterNow = hero
    ? getWaterNowState(hero, isRunning, isSending, isWaiting)
    : null;
  // The first load failed, so there is nothing to show yet
  const isFirstLoadFailed = data === null && isError;

  // Once the pump is on, the device has picked up the request
  useEffect(() => {
    if (isRunning) setIsWaiting(false);
  }, [isRunning]);

  const handleRetry = () => setRefetchCount((count) => count + 1);

  const showToast = (message, type = "success") => {
    clearTimeout(toastTimer.current);
    setToast({ open: true, message, type });
    toastTimer.current = setTimeout(
      () => setToast((t) => ({ ...t, open: false })),
      2500,
    );
  };

  const handleWaterNow = async () => {
    setIsSending(true);

    try {
      const response = await fetch(`${API_BASE_URL}/dashboard/pump/start`, {
        method: "POST",
        credentials: "include",
      });

      if (!response.ok) {
        const result = await response.json();
        showToast(result.error ?? "Couldn't start the pump. Try again.", "error");
        return;
      }

      showToast("Watering will start in a few seconds");
      setIsWaiting(true);
      // If the device never answers, let the farmer try again
      setTimeout(() => setIsWaiting(false), REQUEST_WAIT_SECONDS * 1000);
    } catch {
      showToast("Couldn't start the pump. Try again.", "error");
    } finally {
      setIsSending(false);
    }
  };
  const name = data?.user?.name
  const fistName = name?.split(" ")[0]

  return (
    <AppScreen activeTab="overview">
      <Toast open={toast.open} type={toast.type} message={toast.message} />

      {/* Header: wordmark, live status, greeting */}
      <header className="flex flex-col gap-3.5">
        <div className="flex items-center justify-between">
          <p className="text-wordmark text-ink">ecolink</p>
          {hero && (
            <Pill
              tone={isLive ? "limeSoft" : "gray"}
              dot={isLive ? "lime" : "muted"}
              size="md"
            >
              {hero.headerText}
            </Pill>
          )}
          {data === null && !isError && (
            <Skeleton width={140} height={28} borderRadius={999} />
          )}
        </div>

        <div>
          <p className="text-body text-slate">
            {data && formatDate(data.serverTime)}
            {data === null && !isError && <Skeleton width={140} />}
          </p>
          <h1 className="text-page text-ink">
            {data?.user.name ? `Good day, ${fistName}` : "Good day"}
          </h1>
        </div>
      </header>

      {isFirstLoadFailed ? (
        <ErrorState message="We couldn't load your field." onRetry={handleRetry} />
      ) : (
        <>
        {/* Desktop: hero on the left, small cards in a 340px column on the right */}
        <div className="grid gap-3.5 lg:grid-cols-[1fr_340px] lg:items-start lg:gap-6">
          <div className="flex flex-col gap-3.5">
            {hero ? (
              <MoistureHero
                status={hero.status}
                fieldName={data.device.name}
                // A failed soil sensor shows 0 for now (no design for that state yet)
                moisture={data.state?.soilMoisturePercent ?? 0}
                pumpOn={data.thresholds.startPercent}
                pumpOff={data.thresholds.stopPercent}
                pillText={hero.pillText}
                message={hero.message}
                temperature={data.state?.temperatureC ?? "--"}
                humidity={data.state?.humidityPercent ?? "--"}
                waterToday={data.today.litres}
              />
            ) : (
              <Skeleton height={400} borderRadius={36} />
            )}
          </div>

          <div className="flex flex-col gap-3.5">
            <div className="grid grid-cols-2 gap-3.5">
              {data ? (
                <>
                  <Card variant="hero" className="px-5 py-3.5">
                    <Stat
                      size="lg"
                      labelOnTop
                      label="Flow rate"
                      value={(data.state?.flowRateLpm).toFixed(2) ?? 0}
                      unit="L/min"
                      accentUnit
                    />
                  </Card>
                  <Card variant="hero" className="px-5 py-3.5">
                    <Stat
                      size="lg"
                      labelOnTop
                      label="Waterings today"
                      value={data.today.waterings}
                    />
                  </Card>
                </>
              ) : (
                <>
                  <Skeleton height={82} borderRadius={36} />
                  <Skeleton height={82} borderRadius={36} />
                </>
              )}
            </div>

            {data ? (
              <Card
                variant="hero"
                className="flex flex-col gap-3.5 pt-3.5 pr-3.5 pb-4.5 pl-6"
              >
                <div className="flex items-center justify-between">
                  <Stat
                    labelOnTop
                    label="Last watering"
                    value={
                      data.lastWatering
                        ? `${formatTime(data.lastWatering.startedAt)} · ${data.lastWatering.litres ?? "--"} L`
                        : "No waterings yet"
                    }
                  />
                  <Link
                    href="/history"
                    aria-label="Go to History"
                    className="flex size-13 items-center justify-center rounded-full bg-dark-card text-lime"
                  >
                    <ArrowRightIcon className="size-5.5" />
                  </Link>
                </div>

                {/* <div className="h-px bg-line" /> */}

                {/* <div className="flex items-center justify-between">
                  <div>
                    <p className="text-row text-ink">Need water sooner?</p>
                    <p className="text-small text-slate">
                      {waterNow.helper}
                    </p>
                  </div>
                  <button
                    type="button"
                    onClick={handleWaterNow}
                    disabled={waterNow.disabled}
                    className="bg-lime-button flex items-center gap-2 rounded-full py-2.5 pr-4.5 pl-4 text-card text-ink disabled:cursor-not-allowed disabled:opacity-50"
                  >
                    <Image src="/icons/water-drop.svg" alt="" width={18} height={18} />
                    Water now
                  </button>
                </div> */}
              </Card>
            ) : (
              <Skeleton height={81} borderRadius={36} />
            )}
          </div>
        </div>
        </>
      )}
    </AppScreen>
  );
}
