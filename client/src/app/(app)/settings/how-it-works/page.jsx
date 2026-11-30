import { AppScreen } from "@/components/layout/AppScreen";
import { Card } from "@/components/ui/Card";
import { MoistureTrack } from "@/components/ui/MoistureTrack";
import { PageHeader } from "@/components/ui/PageHeader";

const STEPS = [
  {
    title: "Sensors read your field",
    body: "A soil moisture sensor checks how wet the soil is. Another reads air temperature and humidity.",
  },
  {
    title: "The device decides",
    body: "When the soil drops to the lower mark, the pump turns on. At the upper mark, it turns off.",
  },
  {
    title: "Water flows to your crops",
    body: "The pump sends water from the tank through the drip lines. A flow sensor counts the litres used.",
  },
  {
    title: "Safety limits protect the system",
    body: "The pump has a time limit and a rest period. If something looks wrong, you get an alert.",
  },
  {
    title: "You stay informed",
    body: "See live readings on Overview and past waterings in History. Alerts reach your phone even when the app is closed.",
  },
];

export default function HowItWorksPage() {
  return (
    <AppScreen width="narrow">
      <PageHeader title="How EcoLink works" backHref="/settings" />

      <Card className="flex flex-col gap-2.5 px-4.5 pt-4 pb-3.5">
        <h2 className="text-card text-ink">The pump has two marks</h2>
        <p className="text-caption text-slate">Soil moisture decides when it waters.</p>
        <MoistureTrack value={52} on={35} off={55} tone="light" />
      </Card>

      <Card className="px-4.5 py-1.5">
        <ol className="divide-y divide-line">
          {STEPS.map((step, index) => (
            <li key={step.title} className="flex items-start gap-3.5 py-3">
              <span className="flex size-7 shrink-0 items-center justify-center rounded-full bg-lime-soft text-card text-lime-deep">
                {index + 1}
              </span>
              <div className="flex flex-col gap-0.5">
                <h3 className="text-card text-ink">{step.title}</h3>
                <p className="text-caption text-slate">{step.body}</p>
              </div>
            </li>
          ))}
        </ol>
      </Card>
    </AppScreen>
  );
}
