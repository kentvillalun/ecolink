"use client";

import { useEffect, useState } from "react";
import { useRouter } from "next/navigation";
import { Page } from "@/components/layout/Page";
import { LogoWithName } from "@/components/branding/LogoWithName";
import Link from "next/link";

export default function LoginPage() {
  const router = useRouter();
  const [showPassword, setShowPassword] = useState(false);
  useEffect(() => {
    const hasSeen = localStorage.getItem("hasSeenOnboarding");

    if (!hasSeen) [router.replace("/onboarding")];
  }, []);

  return (
    <Page>
      <div className="max-w-4xl w-full flex flex-col items-start justify-between">
        <LogoWithName />

        <div className="flex flex-col gap-4 w-full md:flex-row">
          <div className="flex flex-col gap-2 w-full md:max-w-xs">
            <p className="text-[44px] font-extrabold text-ink">
              Welcome <span className="text-lime-text">back</span>
            </p>
            <p className="text-[16px] text-slate font-medium">
              Log in to see your field
            </p>
            <div />
          </div>

          <div className="flex flex-col gap-4 w-full">
            <div className="flex flex-col gap-2 w-full">
              <label
                htmlFor="phoneNumber"
                className="text-[13px] font-semibold text-slate"
              >
                Phone number
              </label>
              <input
                type="text"
                name="phoneNumber"
                className="px-5.5 py-4.5 placeholder:text-muted rounded-full outline-muted outline w-full bg-white"
                placeholder="0917 123 4567"
              />
            </div>

            <div className="flex flex-col gap-2 w-full">
              <label
                htmlFor="password"
                className="text-[13px] font-semibold text-slate"
              >
                Password
              </label>
              <div className="px-5.5 py-4.5 rounded-full outline-muted outline w-full bg-white text-[16px] flex flex-row gap-1">
                <input
                  type={`${showPassword ? "text" : "password"}`}
                  name="password"
                  className="placeholder:text-muted flex-1 outline-none"
                  placeholder="At least 8 characters"
                />
                <button
                  className="text-muted"
                  onClick={() => setShowPassword((prev) => !prev)}
                >
                  {showPassword ? "Hide" : "Show"}
                </button>
              </div>
            </div>

            <p className="text-slate font-medium text-[14px]">
              Forgot your password? Contact your provider.
            </p>

            <div className="md:flex flex-col gap-4 w-full items-center hidden pt-6">
              <button className="bg-dark-card text-white font-bold text-[18px] p-7.5 rounded-full w-full">
                Log in
              </button>
              <div className="text-[15px] font-medium text-stale">
                First time?{" "}
                <Link href={"/activate"} className="font-bold text-lime-text">
                  Activate your account
                </Link>
              </div>
            </div>
          </div>
        </div>

        <div className="h-31.25 hidden md:flex" />
        <div className="flex flex-col gap-4 w-full items-center md:hidden">
          <button className="bg-dark-card text-white font-bold text-[18px] p-7.5 rounded-full w-full">
            Log in
          </button>
          <div className="text-[15px] font-medium text-stale">
            First time?{" "}
            <Link href={"/activate"} className="font-bold text-lime-text">
              Activate your account
            </Link>
          </div>
        </div>
      </div>
    </Page>
  );
}
