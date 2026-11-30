// One filter button above the timeline: "All", "Waterings", "Alerts".
// UI only: selected is passed in, clicking does nothing yet.
export const FilterChip = ({ selected = false, children }) => {
  return (
    <button
      type="button"
      aria-pressed={selected}
      className={`rounded-full px-4 py-2 text-row ${selected ? "bg-ink text-white" : "border border-line bg-white text-slate"}`}
    >
      {children}
    </button>
  );
};
