"use client";

import { useState, useEffect } from "react";
import { API_BASE_URL } from "@/lib/config";
import { handleUnauthorized } from "@/lib/handleUnauthorized";

// GET a backend path, e.g. useFetch({ url: "/auth/me" }).
// No url means "don't fetch yet". Bump refetchCount to fetch again.
export const useFetch = ({ url, refetchCount }) => {
  const [isLoading, setIsLoading] = useState(false);
  const [error, setError] = useState("");
  const [isError, setIsError] = useState(false);
  const [data, setData] = useState(null);

  useEffect(() => {
    const fetchData = async () => {
      try {
        setIsLoading(true);

        const response = await fetch(`${API_BASE_URL}${url}`, {
          method: "GET",
          credentials: "include",
        });

        // Checked first, so a 401 with a non-JSON body still logs out
        if (response.status === 401) {
          handleUnauthorized();
          return;
        }

        const result = await response.json();

        if (!response.ok) {
          setError("There is an error fetching data");
          setIsError(true);
          return;
        }

        setData(result);
        // Cleared only on success, so a failing refetch does not flicker
        setIsError(false);
      } catch {
        setIsError(true);
        setError("Fetching failed");
      } finally {
        setIsLoading(false);
      }
    };

    if (!url) return;

    fetchData();
  }, [url, refetchCount]);

  return { isLoading, isError, data, error };
};
