import { AppScreen } from "@/components/layout/AppScreen";
import { Card } from "@/components/ui/Card";
import { PageHeader } from "@/components/ui/PageHeader";
import { SectionLabel } from "@/components/ui/SectionLabel";
import { SettingsRow } from "@/components/settings/SettingsRow";
import { Toggle } from "@/components/settings/Toggle";

// UI scaffold only. All values below are placeholders from the Figma file.
export default function SettingsPage() {
  return (
    <AppScreen activeTab="settings" width="narrow" className="gap-1.5">
      <PageHeader title="Settings" />

      <section className="flex flex-col gap-1">
        <SectionLabel>Account</SectionLabel>
        <Card>
          <ul>
            <SettingsRow label="Name" value="Juan" />
            <SettingsRow label="Phone number" value="+63 917 123 4567" />
            <SettingsRow label="Log out" tone="danger" />
          </ul>
        </Card>
      </section>

      <section className="flex flex-col gap-1">
        <SectionLabel>Device</SectionLabel>
        <Card>
          <ul>
            <SettingsRow
              label="Status"
              value={
                <span className="flex items-center gap-2">
                  <span className="size-2 rounded-full bg-lime" />
                  Online · updated 5s ago
                </span>
              }
            />
            <SettingsRow
              label="Pump on / off"
              description="Set during device setup"
              value="35% / 55%"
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
            <SettingsRow label="How EcoLink works" tone="link" href="/settings/how-it-works" />
            <SettingsRow label="Terms and Conditions" tone="link" href="/terms" />
            <SettingsRow label="Privacy Policy" tone="link" href="/privacy" />
          </ul>
        </Card>
      </section>
    </AppScreen>
  );
}
