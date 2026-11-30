import Image from "next/image";

// Shown when the phone has no internet (app shell fallback).
// UI only: "Try again" does nothing yet.
export default function OfflinePage() {
  return (
    <main className="flex min-h-svh flex-col bg-ground px-5 pt-6 pb-8 md:pt-12">
      <div className="mx-auto flex w-full max-w-140 flex-1 flex-col">
        <p className="text-wordmark text-ink">ecolink</p>

        <div className="flex flex-1 flex-col items-center justify-center gap-3.5 text-center">
          <div className="flex size-24 items-center justify-center rounded-full bg-chip-gray">
            <Image src="/figma/wifi-off.svg" alt="" width={40} height={40} />
          </div>

          <h1 className="text-page text-ink">You&apos;re offline</h1>
          <p className="max-w-72.5 text-body-lg text-slate">
            EcoLink can&apos;t reach the internet. Your system keeps watering on its
            own. Only this phone can&apos;t see it.
          </p>

          <button
            type="button"
            className="mt-2.5 rounded-full bg-dark-card px-11 py-4.25 text-button text-white"
          >
            Try again
          </button>
        </div>
      </div>
    </main>
  );
}
