// Small uppercase label above a group of cards, e.g. "ACCOUNT" on Settings.
// Write the text normally; text-label makes it uppercase.
export const SectionLabel = ({ children }) => {
  return <h2 className="pl-1.5 text-label text-slate">{children}</h2>;
};
