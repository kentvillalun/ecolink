// On/off switch. UI only: shows the state you pass in, clicking does nothing yet.
export const Toggle = ({ on = false, label }) => {
  return (
    <button
      type="button"
      role="switch"
      aria-checked={on}
      aria-label={label}
      className={`relative h-7.5 w-12.5 shrink-0 rounded-full ${on ? "bg-lime" : "bg-seg-off"}`}
    >
      <span
        className={`absolute top-0.5 size-6.5 rounded-full bg-white shadow-card ${on ? "right-0.5" : "left-0.5"}`}
      />
    </button>
  );
};
