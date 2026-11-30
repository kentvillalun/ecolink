import Link from "next/link";
import { ArrowRightIcon } from "@heroicons/react/24/solid";
import { AppScreen } from "@/components/layout/AppScreen";
import { Card } from "@/components/ui/Card";
import { Pill } from "@/components/ui/Pill";
import { Stat } from "@/components/ui/Stat";
import { MoistureHero } from "@/components/overview/MoistureHero";

// UI scaffold only. All values below are placeholders from the Figma file.
//
// Other Figma states, for when this gets wired up:
// - Device offline: <Pill tone="gray" dot="muted">Device offline</Pill>
//                   <MoistureHero status="deviceOffline" pillText="Unknown"
//                     message="No data since 9:52 AM. Check the device." ... />
// - Phone offline:  <Pill tone="gray" dot="muted">Offline</Pill>
//                   <MoistureHero status="phoneOffline"
//                     message="You're offline. Saved at 9:58 AM." ... />
// - Pump paused:    <MoistureHero status="paused" pillText="Paused" moisture={42}
//                     message="Runtime limit reached. Resumes 10:40 AM." ... />
export default function OverviewPage() {
  return (
    <AppScreen activeTab="overview">
      {/* Header: wordmark, live status, greeting */}
      <header className="flex flex-col gap-3.5">
        <div className="flex items-center justify-between">
          <p className="text-wordmark text-ink">ecolink</p>
          <Pill tone="limeSoft" dot="lime" size="md">
            Live · updated 5s ago
          </Pill>
        </div>

        <div>
          <p className="text-body text-slate">Friday, November 27</p>
          <h1 className="text-page text-ink">Good morning, Juan</h1>
        </div>
      </header>

      {/* Desktop: hero on the left, small cards in a 340px column on the right */}
      <div className="grid gap-3.5 lg:grid-cols-[1fr_340px] lg:items-start lg:gap-6">
        <MoistureHero
          status="live"
          fieldName="Field 1"
          moisture={52}
          pumpOn={35}
          pumpOff={55}
          pillText="Pump off"
          message="Soil's wet enough. The pump is resting."
          temperature={29}
          humidity={68}
          waterToday={12.4}
        />

        <div className="flex flex-col gap-3.5">
          <div className="grid grid-cols-2 gap-3.5">
            <Card variant="hero" className="px-5 py-3.5">
              <Stat size="lg" labelOnTop label="Flow rate" value={0} unit="L/min" accentUnit />
            </Card>
            <Card variant="hero" className="px-5 py-3.5">
              <Stat size="lg" labelOnTop label="Waterings today" value={1} />
            </Card>
          </div>

          <Card variant="hero" className="flex items-center justify-between py-3.5 pr-3.5 pl-6">
            <Stat labelOnTop label="Last watering" value="9:40 AM · 12.4 L" />
            <Link
              href="/history"
              aria-label="Go to History"
              className="flex size-13 items-center justify-center rounded-full bg-dark-card text-lime"
            >
              <ArrowRightIcon className="size-5.5" />
            </Link>
          </Card>
        </div>
      </div>
    </AppScreen>
  );
}
