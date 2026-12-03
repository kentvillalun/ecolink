"use client";

import { useEffect, useState } from "react";
import { useRouter } from "next/navigation";
import { useForm } from "react-hook-form";
import { Page } from "@/components/layout/Page";
import { LogoWithName } from "@/components/branding/LogoWithName";
import { InlineError } from "@/components/ui/InlineError";
import Link from "next/link";
import { yupResolver } from "@hookform/resolvers/yup";
import * as yup from "yup";
import { ButtonSpinner } from "@/components/ui/ButtonSpinner";
import { API_BASE_URL } from "@/lib/config";


const schema = yup.object().shape({
  phoneNumber: yup
    .string()
    .required("Phone number is required")
    .matches(/^09\d{9}$/, "Enter a valid 11-digit contact number"),
  activationCode: yup.string().required("Activation code is required"),
  password: yup
    .string()
    .required("Password is required")
    .min(8, "Password must be at least 8 characters")
    .max(16, "Password must not exceed 16 characters")
    .matches(/[0-9]/, "Password must contain at least one number")
    .matches(/[a-z]/, "Password must contain at least one lowercase letter")
    .matches(/[A-Z]/, "Password must contain at least one uppercase letter")
    .matches(
      /[^a-zA-Z0-9]/,
      "Password must contain at least one special character",
    ),
  confirmPassword: yup
    .string()
    .required("Please confirm password")
    .oneOf([yup.ref("password")], "Passwords do not match"),
});

export default function ActivatePage() {
  const router = useRouter();
  const [showPassword, setShowPassword] = useState(false);
  const [showConfirmPassword, setShowConfirmPassword] = useState(false);
  const [success, setSuccess] = useState("");

  const {
    register,
    handleSubmit,
    setError,
    reset,
    formState: { errors, isSubmitting },
  } = useForm({
    resolver: yupResolver(schema),
    defaultValues: {
      phoneNumber: "",
      activationCode: "",
      password: "",
      confirmPassword: "",
    },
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
      const res = await fetch(`${API_BASE_URL}/auth/activate`, {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify({
          phoneNumber: values.phoneNumber,
          activationCode: values.activationCode,
          password: values.password,
        }),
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
      setTimeout(() => {
        reset()
        router.replace("/login");
        setSuccess("")
      }, 1500);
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
        className="max-w-4xl w-full flex flex-col items-start justify-between md:gap-5"
      >
        <LogoWithName />

        <div className="flex flex-col gap-4 w-full md:flex-row md:gap-10 md:justify-between md:mt-0 mt-10">
          <div className="flex flex-col gap-2 w-full md:max-w-sm md:mt-20">
            <p className="text-[44px] font-extrabold text-ink">
              Activate <span className="text-lime-text">account</span>
            </p>
            <p className="text-[16px] text-slate font-medium">
              Enter the code your provider gave you, then choose a password.
            </p>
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
                className={`px-5.5 py-4.5 placeholder:text-muted rounded-full ${errors.phoneNumber?.message || hasCredentialError ? "outline-2 outline-error-line" : "outline-muted"} outline w-full text-[16px] bg-white`}
                placeholder="09171234567"
              />
              {errors.phoneNumber?.message && (
                <InlineError error={errors.phoneNumber?.message} />
              )}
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
                className={`px-5.5 py-4.5 text-[16px] placeholder:text-muted rounded-full ${errors.activationCode?.message || hasCredentialError ? "outline-2 outline-error-line" : "outline-muted"} outline w-full bg-white`}
                placeholder="K7QM4XPD"
              />
              {errors.activationCode?.message && (
                <InlineError error={errors.activationCode?.message} />
              )}
            </div>

            <InlineError
              error={hasCredentialError ? serverError.message : null}
              noBg={false}
            />

            <div className="flex flex-col gap-2 w-full">
              <label
                htmlFor="password"
                className="text-[13px] font-semibold text-slate"
              >
                Password
              </label>
              <div
                className={`px-5.5 py-4.5 rounded-full outline w-full bg-white text-[16px] flex flex-row gap-1 ${errors.password?.message ? "outline-2 outline-error-line" : "outline-muted"}`}
              >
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
              {errors.password?.message && (
                <InlineError error={errors.password?.message} />
              )}
            </div>

            <div className="flex flex-col gap-2 w-full">
              <label
                htmlFor="confirmPass"
                className="text-[13px] font-semibold text-slate"
              >
                Confirm password
              </label>
              <div
                className={`px-5.5 py-4.5 rounded-full outline w-full bg-white text-[16px] flex flex-row gap-1 ${errors.confirmPassword?.message ? "outline-2 outline-error-line" : "outline-muted"}`}
              >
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
              {errors.confirmPassword?.message && (
                <InlineError error={errors.confirmPassword?.message} />
              )}
            </div>

            <InlineError
              error={
                serverError && !hasCredentialError ? serverError.message : null
              }
              noBg={false}
            />

            {success && (
              <p
                role="status"
                className="text-lime-text font-medium text-[14px]"
              >
                {success}
              </p>
            )}

            <div className="md:flex flex-col gap-4 w-full items-center hidden pt-6">
              <div className="flex flex-col w-full gap-1">
                <button
                  type="submit"
                  disabled={isSubmitting || Boolean(success)}
                  className="bg-dark-card text-white font-bold text-[18px] p-7.5 rounded-full w-full flex flex-row items-center gap-2 justify-center"
                >
                  {isSubmitting ? "Activating..." : "Activate"}
                  {isSubmitting && <ButtonSpinner />}
                </button>
                <p className="text-[15px] font-medium text-stale text-center">
                  By activating you agree to the{" "}
                  <Link href={"/terms"} className="font-bold text-lime-text">
                    Terms and Conditions
                  </Link>{" "}
                  and{" "}
                  <Link href={"/privacy"} className="font-bold text-lime-text">
                    Privacy Policy
                  </Link>
                </p>
              </div>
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
        <div className="flex flex-col gap-4 w-full items-center md:hidden mt-10">
          <div className="flex flex-col w-full gap-1">
            <button
              type="submit"
              disabled={isSubmitting || Boolean(success)}
              className="bg-dark-card text-white font-bold text-[18px] p-7.5 rounded-full w-full flex flex-row items-center gap-2 justify-center"
            >
              {isSubmitting ? "Activating..." : "Activate"}
              {isSubmitting && <ButtonSpinner />}
            </button>
            <p className="text-[15px] font-medium text-stale text-center">
              By activating you agree to the{" "}
              <Link href={"/terms"} className="font-bold text-lime-text">
                Terms and Conditions
              </Link>{" "}
              and{" "}
              <Link href={"/privacy"} className="font-bold text-lime-text">
                Privacy Policy
              </Link>
            </p>
          </div>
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
