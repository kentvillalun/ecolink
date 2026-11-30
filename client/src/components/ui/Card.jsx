// The card surfaces used across the app.
// white:   list cards and small cards (28px corners)
// hero:    big white cards (36px corners): Overview tiles, detail hero
// dark:    green-black gradient card: Overview hero, History summary
// offline: grey card shown when the device is offline
const VARIANTS = {
  white: "bg-white rounded-card shadow-card",
  hero: "bg-white rounded-hero shadow-card",
  dark: "bg-dark-card rounded-hero text-white",
  offline: "bg-offline rounded-hero outline outline-offline-line",
};

// className is for layout only (padding, gap, flex). Change the look with variant.
export const Card = ({ variant = "white", className = "", children }) => {
  return (
    <div className={`relative overflow-hidden ${VARIANTS[variant]} ${className}`}>
      {children}
    </div>
  );
};
