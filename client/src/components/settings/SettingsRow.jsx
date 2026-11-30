import Link from "next/link";

// Label color for each kind of row.
const TONES = {
  default: "text-ink", // Name, Phone number, Status...
  link: "text-lime-text", // How EcoLink works, Terms, Privacy
  danger: "text-error", // Log out
};

// One row in a Settings card.
// - label:       left text
// - description: small grey text under the label (optional)
// - value:       right-side text, or any element (dot + text, Toggle)
// - href:        turns the row into a link
// Rows sit inside a <ul> in a <Card>; the divider between rows is inset (mx-4.5).
export const SettingsRow = ({ label, description, value, tone = "default", href }) => {
  const content = (
    <>
      <div>
        <p className={`text-row ${TONES[tone]}`}>{label}</p>
        {description && <p className="text-small text-slate">{description}</p>}
      </div>
      {value && <div className="shrink-0 text-body text-slate">{value}</div>}
    </>
  );

  const rowClass = "flex items-center justify-between gap-4 py-3.5";

  return (
    <li className="mx-4.5 border-b border-line last:border-b-0">
      {href ? (
        <Link href={href} className={rowClass}>
          {content}
        </Link>
      ) : (
        <div className={rowClass}>{content}</div>
      )}
    </li>
  );
};
