"use client";

import { useRouter } from "next/navigation";
import { ChevronLeftIcon } from "@heroicons/react/24/outline";
import { Page } from "@/components/layout/Page";

const LAST_UPDATED = "November 27, 2026";

// Draft text from the Figma screen. Rewrite it in your own words and check each claim against the real build.
const SECTIONS = [
  {
    title: "Using EcoLink",
    body: "EcoLink helps you monitor and water your crops. Use it only for that purpose and keep your login private.",
  },
  {
    title: "Your account",
    body: "The EcoLink team creates your account for your phone number. You are responsible for what happens under your login. Tell us if you think someone else is using it.",
  },
  {
    title: "Automatic watering",
    body: "EcoLink waters your crops by itself using sensor readings. Sensors can be wrong or fail, so please check your field yourself from time to time. EcoLink does not guarantee crop results.",
  },
  {
    title: "Alerts",
    body: "We send alerts when we can. They may be late or missed if your phone is offline or notifications are off.",
  },
  {
    title: "School project",
    body: "EcoLink is a school project of the University of Northern Philippines. It is provided as is, without warranty.",
  },
  {
    title: "Changes",
    body: "We may update these terms. If we do, we will change the date above.",
  },
];

export default function TermsPage() {
  const router = useRouter();

  return (
    <Page>
      <div className="w-full max-w-140 flex flex-col gap-4">
        <div className="flex items-center gap-3">
          <button
            type="button"
            onClick={() => router.back()}
            aria-label="Go back"
            className="size-10 shrink-0 rounded-full bg-white flex items-center justify-center text-ink"
          >
            <ChevronLeftIcon className="size-5" strokeWidth={2.5} />
          </button>
          <div>
            <h1 className="text-[24px] font-extrabold text-ink">
              Terms and Conditions
            </h1>
            <p className="text-[13px] font-medium text-muted">
              Last updated {LAST_UPDATED}
            </p>
          </div>
        </div>

        <div className="bg-white rounded-card shadow-card p-5 flex flex-col gap-4">
          {SECTIONS.map((section) => (
            <section key={section.title} className="flex flex-col gap-0.5">
              <h2 className="text-[15px] font-extrabold text-ink">{section.title}</h2>
              <p className="text-[14px] font-medium text-slate leading-relaxed">
                {section.body}
              </p>
            </section>
          ))}
        </div>
      </div>
    </Page>
  );
}
