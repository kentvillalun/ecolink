import { hapticTrigger } from "ios-haptics";
import Image from "next/image";
import Link from "next/link";

// Icons are exported from Figma (public/icons/nav). Their colors are baked in:
// outline = slate (inactive), solid = lime (active).
const TABS = [
  {
    key: "overview",
    label: "Overview",
    href: "/overview",
    icon: { src: "/icons/nav/overview-outline.svg", width: 21.5, height: 21.14 },
    activeIcon: { src: "/icons/nav/overview-solid.svg", width: 20.34, height: 20 },
  },
  {
    key: "history",
    label: "History",
    href: "/history",
    icon: { src: "/icons/nav/history-outline.svg", width: 21.5, height: 21.5 },
    activeIcon: { src: "/icons/nav/history-solid.svg", width: 20, height: 20 },
  },
  {
    key: "settings",
    label: "Settings",
    href: "/settings",
    icon: { src: "/icons/nav/settings-outline.svg", width: 21.52, height: 20.38 },
    activeIcon: { src: "/icons/nav/settings-solid.svg", width: 20.01, height: 18.88 },
  },
];

// Floating pill at the bottom of the screen. The active tab is a wider dark pill.
// Its size lives in globals.css (--bottom-nav-height, --bottom-nav-gap).
export const BottomNav = ({ activeTab }) => {
  return (
    <nav
      aria-label="Main"
      className="pointer-events-none fixed inset-x-0 bottom-[calc(var(--bottom-nav-gap)+env(safe-area-inset-bottom))] flex justify-center"
    >
      <div className="pointer-events-auto flex h-(--bottom-nav-height) items-center gap-1 rounded-full bg-white p-1.5 shadow-nav">
        {TABS.map((tab) => {
          const isActive = tab.key === activeTab;
          const icon = isActive ? tab.activeIcon : tab.icon;

          return (
            <Link
              key={tab.key}
              href={tab.href}
              aria-label={tab.label}
              ref={hapticTrigger}
              aria-current={isActive ? "page" : undefined}
              className={`flex h-14 items-center justify-center rounded-full ${isActive ? "w-24 bg-dark-card" : "w-14"}`}
            >
              <span className="flex size-6 items-center justify-center">
                <Image src={icon.src} alt="" width={icon.width} height={icon.height} />
              </span>
            </Link>
          );
        })}
      </div>
    </nav>
  );
};
