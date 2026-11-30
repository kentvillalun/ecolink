// Renders nothing when there is no message, so callers can pass it unconditionally
export const InlineError = ({ children }) => {
  if (!children) return null;

  return (
    <p
      role="alert"
      className="bg-error-soft text-error font-semibold text-[14px] rounded-[20px] px-4.5 py-3.5"
    >
      {children}
    </p>
  );
};
