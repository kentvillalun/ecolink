// One filter button above the timeline: "All", "Waterings", "Alerts".
// The page decides which chip is selected and what a click does.
export const FilterChip = ({ selected = false, onClick, children }) => {
  return (
    <button
      type="button"
      onClick={onClick}
      aria-pressed={selected}
      className={`rounded-full px-4 py-2 text-row ${selected ? "bg-dark-card text-white" : "border border-line bg-white text-slate"}`}
    >
      {children}
    </button>
  );
};
