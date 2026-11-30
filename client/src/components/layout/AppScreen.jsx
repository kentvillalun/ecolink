import { twMerge } from "tailwind-merge";
import { BottomNav } from "@/components/layout/BottomNav";

// How wide the page content can grow.
// wide:   Overview, History (560px on tablets, 896px on desktop with two columns)
// narrow: Settings and detail pages (560px everywhere)
const WIDTHS = {
  wide: "max-w-140 lg:max-w-4xl",
  narrow: "max-w-140",
};

// Wraps every screen inside the app.
// - Pass activeTab ("overview" | "history" | "settings") to show the bottom nav.
// - Leave activeTab out on pages without the nav (detail pages).
// The whole page scrolls; pb-above-nav keeps the content above the nav.
export const AppScreen = ({
  children,
  activeTab,
  width = "wide",
  className = "",
}) => {
  const hasBottomNav = Boolean(activeTab);

  return (
    <>
      <main
        className={`min-h-svh bg-ground px-5 pt-6 md:pt-12 ${hasBottomNav ? "pb-above-nav" : "pb-8"}`}
      >
        <div
          className={twMerge(
            "mx-auto flex w-full flex-col gap-3.5",
            WIDTHS[width],
            className,
          )}
        >
          {children}
        </div>
      </main>

      {hasBottomNav && <BottomNav activeTab={activeTab} />}
    </>
  );
};
