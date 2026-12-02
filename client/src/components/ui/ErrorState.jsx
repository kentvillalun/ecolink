import { Card } from "@/components/ui/Card";

// Shown in place of a page's content when its first load fails.
// onRetry runs when the farmer taps "Try again".
export const ErrorState = ({ message, onRetry }) => {
  return (
    <Card className="flex flex-col items-center gap-3.5 px-6 py-10 text-center">
      <p role="alert" className="text-body text-ink">
        {message}
      </p>
      <button
        type="button"
        onClick={onRetry}
        className="rounded-full bg-ink px-5 py-2.5 text-row text-white"
      >
        Try again
      </button>
    </Card>
  );
};
