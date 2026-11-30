"use client";

import { useRouter } from "next/navigation";
import { Page } from "@/components/layout/Page";
import { ChevronLeftIcon } from "@heroicons/react/24/outline";

const LAST_UPDATED = "November 27, 2026";

// Draft text from the Figma screen. Rewrite it in your own words and check each claim against the real build.
const SECTIONS = [
  {
    title: "What we collect",
    body: "Your phone number and name, a password (stored scrambled, never as plain text), readings and watering records from your device, and your notification choice if you turn on push.",
  },
  {
    title: "Why we collect it",
    body: "To show your field data, run your account and send alerts. We do not use it for anything else.",
  },
  {
    title: "Who can see it",
    body: "You and the EcoLink team. We do not sell your data. Push alerts travel through your browser's push service.",
  },
  {
    title: "How long we keep it",
    body: "Your records stay while your account is active. Ask us and we will delete them.",
  },
  {
    title: "Your rights",
    body: "Under the Data Privacy Act of 2012 (RA 10173), you can ask to see, correct or delete your data.",
  },
  {
    title: "Contact",
    body: "[Add the team contact here]",
  },
];

export default function PrivacyPage() {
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
              Privacy Policy
            </h1>
            <p className="text-[13px] font-medium text-muted">
              Last updated {LAST_UPDATED}
            </p>
          </div>
        </div>

        <div className="bg-white rounded-card shadow-card p-5 flex flex-col gap-4">
          {SECTIONS.map((section) => (
            <section key={section.title} className="flex flex-col gap-0.5">
              <h2 className="text-[15px] font-extrabold text-ink">
                {section.title}
              </h2>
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
