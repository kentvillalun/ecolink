"use client";

import { useEffect, useState } from "react";
import { useRouter } from "next/navigation";
import { useForm } from "react-hook-form";
import { Page } from "@/components/layout/Page";
import { LogoWithName } from "@/components/branding/LogoWithName";
import { InlineError } from "@/components/ui/InlineError";
import Link from "next/link";

const API_URL = process.env.NEXT_PUBLIC_API_URL;

export default function ActivatePage() {
  const router = useRouter();
  const [showPassword, setShowPassword] = useState(false);
  const [showConfirmPassword, setShowConfirmPassword] = useState(false);
  const [success, setSuccess] = useState("");

  const {
    register,
    handleSubmit,
    setError,
    formState: { errors, isSubmitting },
  } = useForm({
    defaultValues: {
      phoneNumber: "",
      activationCode: "",
      password: "",
      confirmPassword: "",
    },
  });

  // The server error is stored as a root error: its type holds the HTTP status
  const serverError = errors.root?.serverError;
  // 401 means the credentials were wrong: those fields get the red outline
  const hasCredentialError = serverError?.type === "401";

  useEffect(() => {
    const hasSeen = localStorage.getItem("hasSeenOnboarding");

    if (!hasSeen) [router.replace("/onboarding")];
  }, []);

  const onSubmit = async (values) => {
    try {
      const res = await fetch(`${API_URL}/auth/activate`, {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify(values),
      });
      const data = await res.json();

      if (!res.ok) {
        setError("root.serverError", {
          type: String(res.status),
          message: data.error ?? "Something went wrong. Please try again.",
        });
        return;
      }

      // Short pause so the farmer can read the message before the redirect
      setSuccess(data.message);
      setTimeout(() => router.replace("/login"), 1500);
    } catch {
      setError("root.serverError", {
        type: "network",
        message: "Cannot reach the server. Check your connection and try again.",
      });
    }
  };

  return (
    <Page>
      <form
        onSubmit={handleSubmit(onSubmit)}
        className="max-w-4xl w-full flex flex-col items-start justify-between"
      >
        <LogoWithName />

        <div className="flex flex-col gap-4 w-full md:flex-row md:gap-10">
          <div className="flex flex-col gap-2 w-full md:max-w-xs">
            <p className="text-[44px] font-extrabold text-ink">
              Activate <span className="text-lime-text">account</span>
            </p>
            <p className="text-[16px] text-slate font-medium">
              Enter the code your provider gave you, then choose a password.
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
                id="phoneNumber"
                {...register("phoneNumber")}
                className={`px-5.5 py-4.5 placeholder:text-muted rounded-full ${hasCredentialError ? "outline-2 outline-error-line" : "outline-muted"} outline w-full text-[16px] bg-white`}
                placeholder="0917 123 4567"
              />
            </div>

            <div className="flex flex-col gap-2 w-full">
              <label
                htmlFor="code"
                className="text-[13px] font-semibold text-slate"
              >
                Activation code
              </label>
              <input
                type="text"
                id="code"
                {...register("activationCode")}
                className={`px-5.5 py-4.5 text-[16px] placeholder:text-muted rounded-full ${hasCredentialError ? "outline-2 outline-error-line" : "outline-muted"} outline w-full bg-white`}
                placeholder="K7QM-4XPD"
              />
            </div>

            <InlineError>{hasCredentialError ? serverError.message : null}</InlineError>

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
                  id="password"
                  {...register("password")}
                  className="placeholder:text-muted flex-1 outline-none"
                  placeholder="At least 8 characters"
                />
                <button
                  type="button"
                  className="text-muted"
                  onClick={() => setShowPassword((prev) => !prev)}
                >
                  {showPassword ? "Hide" : "Show"}
                </button>
              </div>
            </div>

            <div className="flex flex-col gap-2 w-full">
              <label
                htmlFor="confirmPass"
                className="text-[13px] font-semibold text-slate"
              >
                Confirm password
              </label>
              <div className="px-5.5 py-4.5 rounded-full outline-muted outline w-full bg-white text-[16px] flex flex-row gap-1">
                <input
                  type={`${showConfirmPassword ? "text" : "password"}`}
                  id="confirmPass"
                  {...register("confirmPassword")}
                  className="placeholder:text-muted flex-1 outline-none"
                  placeholder="Confirm your password"
                />
                <button
                  type="button"
                  className="text-muted"
                  onClick={() => setShowConfirmPassword((prev) => !prev)}
                >
                  {showConfirmPassword ? "Hide" : "Show"}
                </button>
              </div>
            </div>

            <InlineError>{serverError && !hasCredentialError ? serverError.message : null}</InlineError>
            {success && (
              <p role="status" className="text-lime-text font-medium text-[14px]">
                {success}
              </p>
            )}

            <div className="md:flex flex-col gap-4 w-full items-center hidden pt-6">
              <button
                type="submit"
                disabled={isSubmitting || Boolean(success)}
                className="bg-dark-card text-white font-bold text-[18px] p-7.5 rounded-full w-full"
              >
                {isSubmitting ? "Activating..." : "Activate"}
              </button>
              <div className="text-[15px] font-medium text-stale">
                Already activated?{" "}
                <Link href={"/login"} className="font-bold text-lime-text">
                  Log in
                </Link>
              </div>
            </div>
          </div>
        </div>

        <div className="h-31.25 md:flex hidden"></div>
        <div className="flex flex-col gap-4 w-full items-center md:hidden">
          <button
            type="submit"
            disabled={isSubmitting || Boolean(success)}
            className="bg-dark-card text-white font-bold text-[18px] p-7.5 rounded-full w-full"
          >
            {isSubmitting ? "Activating..." : "Activate"}
          </button>
          <div className="text-[15px] font-medium text-stale">
            Already activated?{" "}
            <Link href={"/login"} className="font-bold text-lime-text">
              Log in
            </Link>
          </div>
        </div>
      </form>
    </Page>
  );
}
