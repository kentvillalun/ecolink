// One day in the History timeline: heading on top, then a white card
// holding that day's rows (pass <HistoryRow /> items as children).
export const TimelineDay = ({ title, date, total, children }) => {
  return (
    <section className="flex flex-col gap-2.5">
      <div className="flex items-center justify-between">
        <div>
          <h2 className="text-stat text-ink">{title}</h2>
          <p className="text-label text-slate">{date}</p>
        </div>
        <p className="text-row text-slate">{total}</p>
      </div>

      {/* ml-5.5 leaves room for the coloured dots on the left of each row */}
      <ul className="ml-5.5 divide-y divide-line rounded-card bg-white shadow-card">
        {children}
      </ul>
    </section>
  );
};
