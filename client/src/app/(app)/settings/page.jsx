"use client";

import { AppScreen } from "@/components/layout/AppScreen";
import { Card } from "@/components/ui/Card";
import { PageHeader } from "@/components/ui/PageHeader";
import { SectionLabel } from "@/components/ui/SectionLabel";
import { SettingsRow } from "@/components/settings/SettingsRow";
import { Toggle } from "@/components/settings/Toggle";
import { SetNameControl } from "@/components/settings/SetNameControl";
import { Toast } from "@/components/ui/Toast";
import { useRef, useState } from "react";
import { API_BASE_URL } from "@/lib/config";
import { useRouter } from "next/navigation";
import { hapticTrigger } from "ios-haptics";
import { useFetch } from "@/hooks/useFetch";
import { formatTime } from "@/lib/formatDate";
import Skeleton from "react-loading-skeleton";
import "react-loading-skeleton/dist/skeleton.css";

export default function SettingsPage() {
  const [toast, setToast] = useState({
    open: false,
    message: "",
    type: "success",
  });
  const router = useRouter();
  const toastTimer = useRef(null);
  const [refetchCount, setRefetchCount] = useState(0);
  const { data: userData, isError } = useFetch({ url: "/auth/me", refetchCount });
  const user = userData?.data;

  const handleRefetchCount = () => setRefetchCount((prev) => prev + 1);

  const showToast = (message, type = "success") => {
    clearTimeout(toastTimer.current);
    setToast({ open: true, message, type });
    toastTimer.current = setTimeout(
      () => setToast((t) => ({ ...t, open: false })),
      2500,
    );
  };

  const handleSaveName = async (name) => {
    try {
      const response = await fetch(`${API_BASE_URL}/auth/me`, {
        method: "PATCH",
        credentials: "include",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify({ name }),
      });

      if (!response.ok) {
        const result = await response.json();
        showToast(result.error ?? "Couldn't save your name. Try again.", "error");
        return;
      }

      showToast("Name saved");
      // Fetch the account again. With a name set, the row shows it.
      handleRefetchCount();
    } catch {
      showToast("Couldn't save your name. Try again.", "error");
    }
  };

  // What the Name row shows on the right
  const getNameValue = () => {
    if (isError) return "--";
    if (!user) return <Skeleton width={120} />;
    if (user.name) return user.name;

    return <SetNameControl onSave={handleSaveName} />;
  };

  // What the Device "Status" row shows on the right
  const getDeviceStatusValue = () => {
    if (isError) return "--";
    if (!user) return <Skeleton width={90} />;
    if (!user.device) return "No device";

    return (
      <span className="flex items-center gap-2">
        <span
          className={`size-2 rounded-full ${user.device.online ? "bg-lime" : "bg-muted"}`}
        />
        {user.device.online ? "Online" : "Offline"}
      </span>
    );
  };

  // What the "Pump on / off" row shows on the right
  const getThresholdsValue = () => {
    if (isError) return "--";
    if (!user) return <Skeleton width={70} />;
    if (!user.device) return "--";

    return `${user.device.startThresholdPercent}% / ${user.device.stopThresholdPercent}%`;
  };

  const handleLogout = async () => {
    try {
      const response = await fetch(`${API_BASE_URL}/auth/logout`, {
        method: "POST",
        credentials: "include",
      });

      if (!response.ok) {
        showToast("Couldn't log out. Try again.", "error");
        return;
      }

      showToast("Logged out successfully", "success");
      setTimeout(() => {
        router.replace("/login");
      }, 2000);
    } catch {
      showToast("Couldn't log out. Try again.", "error");
    }
  };

  return (
    <AppScreen activeTab="settings" width="narrow" className="gap-1.5">
      <Toast open={toast.open} type={toast.type} message={toast.message} />
      <PageHeader title="Settings" />

      <section className="flex flex-col gap-1">
        <SectionLabel>Account</SectionLabel>
        <Card>
          <ul>
            <SettingsRow label="Name" value={getNameValue()} />
            <SettingsRow
              label="Phone number"
              value={
                isError
                  ? "--"
                  : (userData?.data?.phoneNumber ?? <Skeleton width={120} />)
              }
            />
            <button className="" onClick={handleLogout} ref={hapticTrigger}>
              <SettingsRow label="Log out" tone="danger" />
            </button>
          </ul>
        </Card>
        {isError && (
          <div className="text-sm my-5">
            We cannot get your account information.{" "}
            <button
              className="font-bold text-lime-text"
              onClick={handleRefetchCount}
            >
              Please try again
            </button>
          </div>
        )}
      </section>

      <section className="flex flex-col gap-1">
        <SectionLabel>Device</SectionLabel>
        <Card>
          <ul>
            <SettingsRow
              label="Status"
              description={
                user?.device?.lastSeenAt
                  ? `Last seen ${formatTime(user.device.lastSeenAt)}`
                  : undefined
              }
              value={getDeviceStatusValue()}
            />
            <SettingsRow
              label="Pump on / off"
              description="Set during device setup"
              value={getThresholdsValue()}
            />
          </ul>
        </Card>
      </section>

      <section className="flex flex-col gap-1">
        <SectionLabel>Notifications</SectionLabel>
        <Card>
          <ul>
            <SettingsRow
              label="Push notifications"
              description="On iPhone, add EcoLink to your Home Screen first."
              value={<Toggle on label="Push notifications" />}
            />
          </ul>
        </Card>
      </section>

      <section className="flex flex-col gap-1">
        <SectionLabel>About</SectionLabel>
        <Card>
          <ul>
            <SettingsRow label="Version" value="1.0 (prototype)" />
            <SettingsRow
              label="How EcoLink works"
              tone="link"
              href="/settings/how-it-works"
            />
            <SettingsRow
              label="Terms and Conditions"
              tone="link"
              href="/terms"
            />
            <SettingsRow label="Privacy Policy" tone="link" href="/privacy" />
          </ul>
        </Card>
      </section>
    </AppScreen>
  );
}
