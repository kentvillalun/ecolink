import Link from "next/link";
import { ChevronLeftIcon } from "@heroicons/react/24/outline";

// Page title, with an optional subtitle and back button.
// Pass backHref to show the round back button (detail pages).
export const PageHeader = ({ title, subtitle, backHref }) => {
  return (
    <header className="flex items-center gap-3.5">
      {backHref && (
        <Link
          href={backHref}
          aria-label="Go back"
          className="flex size-11 shrink-0 items-center justify-center rounded-full bg-white text-ink shadow-card"
        >
          <ChevronLeftIcon className="size-5" strokeWidth={2.5} />
        </Link>
      )}

      <div>
        <h1 className="text-page text-ink">{title}</h1>
        {subtitle && <p className="text-caption text-slate">{subtitle}</p>}
      </div>
    </header>
  );
};
