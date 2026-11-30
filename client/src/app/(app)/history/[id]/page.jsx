import { AppScreen } from "@/components/layout/AppScreen";
import { WateringDetail } from "@/components/history/WateringDetail";

// UI scaffold only: always shows the watering example.
// To preview the alert design, swap <WateringDetail /> for <AlertDetail />
// (import it from "@/components/history/AlertDetail").
export default function HistoryDetailPage() {
  return (
    <AppScreen width="narrow">
      <WateringDetail />
    </AppScreen>
  );
}
