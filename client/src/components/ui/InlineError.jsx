// Renders nothing when there is no message, so callers can pass it unconditionally
export const InlineError = ({ error, noBg = true }) => {
  if (!error) return null;

  return (
    <p
      role="alert"
      className={`text-error font-semibold text-[14px] ${noBg ? "" : "bg-error-soft rounded-[20px] px-4.5 py-3.5"}`}
    >
      {error}
    </p>
  );
};
