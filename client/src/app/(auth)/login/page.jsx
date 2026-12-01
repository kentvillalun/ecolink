"use client";

import { useEffect, useState } from "react";
import { useRouter } from "next/navigation";
import { useForm } from "react-hook-form";
import { Page } from "@/components/layout/Page";
import { LogoWithName } from "@/components/branding/LogoWithName";
import { InlineError } from "@/components/ui/InlineError";
import Link from "next/link";
import * as yup from "yup";
import { yupResolver } from "@hookform/resolvers/yup";
import { ButtonSpinner } from "@/components/ui/ButtonSpinner";
import { API_BASE_URL } from "@/lib/config";



const schema = yup.object().shape({
  phoneNumber: yup
    .string()
    .required("Phone number is required")
    .matches(/^09\d{9}$/, "Enter a valid 11-digit phone number"),
  password: yup.string().required("Password is required"),
});

export default function LoginPage() {
  const router = useRouter();
  const [showPassword, setShowPassword] = useState(false);

  const {
    register,
    handleSubmit,
    setError,
    reset,
    formState: { errors, isSubmitting },
  } = useForm({
    resolver: yupResolver(schema),
    defaultValues: { phoneNumber: "", password: "" },
    mode: "onTouched",
  });

  // The server error is stored as a root error: its type holds the HTTP status
  const serverError = errors.root?.serverError;
  // 401 means the credentials were wrong: those fields get the red outline
  const hasCredentialError = serverError?.type === "401";

  useEffect(() => {
    const hasSeen = localStorage.getItem("hasSeenOnboarding");

    if (!hasSeen) router.replace("/onboarding");
  }, []);

  const onSubmit = async (values) => {
    try {
      // credentials: "include" lets the browser store the server's cookie
      const res = await fetch(`${API_BASE_URL}/auth/login`, {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        credentials: "include",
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

      reset()
      router.replace("/overview");
    } catch {
      setError("root.serverError", {
        type: "network",
        message:
          "Cannot reach the server. Check your connection and try again.",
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

        <div className="flex flex-col gap-4 w-full md:flex-row md:justify-between">
          <div className="flex flex-col gap-2 w-full md:max-w-xs md:mt-5">
            <p className="text-[44px] font-extrabold text-ink">
              Welcome <span className="text-lime-text">back</span>
            </p>
            <p className="text-[16px] text-slate font-medium">
              Log in to see your field
            </p>
            <div />
          </div>

          <div className="flex flex-col gap-4 w-full md:max-w-md">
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
                className={`px-5.5 py-4.5 placeholder:text-muted rounded-full ${errors.phoneNumber?.message || hasCredentialError ? "outline-2 outline-error-line" : "outline-muted"} outline w-full bg-white`}
                placeholder="09171234567"
              />
              {errors.phoneNumber?.message && (
                <InlineError error={errors?.phoneNumber?.message} />
              )}
            </div>

            <div className="flex flex-col gap-2 w-full">
              <label
                htmlFor="password"
                className="text-[13px] font-semibold text-slate"
              >
                Password
              </label>
              <div
                className={`px-5.5 py-4.5 rounded-full ${errors.password?.message || hasCredentialError ? "outline-2 outline-error-line" : "outline-muted"} outline w-full bg-white text-[16px] flex flex-row gap-1`}
              >
                <input
                  type={`${showPassword ? "text" : "password"}`}
                  id="password"
                  {...register("password")}
                  className="placeholder:text-muted flex-1 outline-none"
                  placeholder="Your password"
                />
                <button
                  type="button"
                  className="text-muted"
                  onClick={() => setShowPassword((prev) => !prev)}
                >
                  {showPassword ? "Hide" : "Show"}
                </button>
              </div>
              {errors.password?.message && (
                <InlineError error={errors?.password.message} />
              )}
            </div>

            <InlineError
              error={serverError && serverError.message}
              noBg={false}
            />

            <p className="text-slate font-medium text-[14px]">
              Forgot your password? Contact your provider.
            </p>

            <div className="md:flex flex-col gap-4 w-full items-center hidden pt-6">
              <button
                type="submit"
                disabled={isSubmitting}
                className="bg-dark-card text-white font-bold text-[18px] p-7.5 rounded-full w-full flex flex-row items-center justify-center gap-2"
              >
                {isSubmitting ? "Logging in..." : "Log in"}
                {isSubmitting && <ButtonSpinner />}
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
          <button
            type="submit"
            disabled={isSubmitting}
            className="bg-dark-card text-white font-bold text-[18px] p-7.5 rounded-full w-full flex flex-row items-center justify-center gap-2"
          >
            {isSubmitting ? "Logging in..." : "Log in"}
            {isSubmitting && <ButtonSpinner />}
          </button>
          <div className="text-[15px] font-medium text-stale">
            First time?{" "}
            <Link href={"/activate"} className="font-bold text-lime-text">
              Activate your account
            </Link>
          </div>
        </div>
      </form>
    </Page>
  );
}
