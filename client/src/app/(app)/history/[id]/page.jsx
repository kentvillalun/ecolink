"use client";

import { Suspense, useState } from "react";
import { useParams } from "next/navigation";
import Skeleton from "react-loading-skeleton";
import "react-loading-skeleton/dist/skeleton.css";
import { AppScreen } from "@/components/layout/AppScreen";
import { ErrorState } from "@/components/ui/ErrorState";
import { PageHeader } from "@/components/ui/PageHeader";
import { AlertDetail } from "@/components/history/AlertDetail";
import { WateringDetail } from "@/components/history/WateringDetail";
import { useFetch } from "@/hooks/useFetch";

// Same shape as a loaded detail page: header, hero, chart, rows
const DetailSkeleton = () => (
  <>
    <PageHeader title="Details" backHref="/history" />
    <Skeleton height={190} borderRadius={36} />
    <Skeleton height={190} borderRadius={28} />
    <Skeleton height={140} borderRadius={28} />
  </>
);

// useParams() is only known at request time, so Next.js needs a Suspense
// boundary around the component that calls it (see the page below).
const HistoryDetail = () => {
  const { id } = useParams();
  const [refetchCount, setRefetchCount] = useState(0);
  const { data, isError } = useFetch({
    url: `/dashboard/history/${id}`,
    refetchCount,
  });

  const handleRetry = () => setRefetchCount((count) => count + 1);

  return (
    <>
      {data?.kind === "watering" && <WateringDetail watering={data} />}
      {data?.kind === "alert" && <AlertDetail alert={data} />}

      {data === null && !isError && <DetailSkeleton />}
      {data === null && isError && (
        <>
          <PageHeader title="Details" backHref="/history" />
          <ErrorState message="We couldn't load this record." onRetry={handleRetry} />
        </>
      )}
    </>
  );
};

export default function HistoryDetailPage() {
  return (
    <AppScreen width="narrow">
      <Suspense fallback={<DetailSkeleton />}>
        <HistoryDetail />
      </Suspense>
    </AppScreen>
  );
}
