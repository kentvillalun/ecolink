"use client";

import { LogoWithName } from "@/components/branding/LogoWithName";
import { Page } from "@/components/layout/Page";
import { AnimatePresence, motion } from "motion/react";
import { useEffect, useState } from "react";
import { ArrowRightIcon } from "@heroicons/react/16/solid";
import { hapticTrigger } from "ios-haptics";
import { useRouter } from "next/navigation";

export default function OnboardingPage() {
  const [step, setStep] = useState(1);
  const pips = [1, 2, 3];
  const router = useRouter();

  useEffect(() => {
    const hasSeen = localStorage.getItem("hasSeenOnboarding")
    if (hasSeen) {
     router.replace("/login")
    }
  }, [])
  return (
    <>
      <Page className="">
        <div className="max-w-4xl flex flex-col justify-between items-center w-full">
          <div className="flex flex-row items-center w-full">
            <motion.div
              className="w-full"
              initial={{ opacity: 0, y: -20 }}
              animate={{ opacity: 1, y: 0 }}
              transition={{ duration: 0.35, ease: "easeOut" }}
            >
              <LogoWithName />
            </motion.div>
            <AnimatePresence>
              {step < 3 && (
                <motion.button
                  className="font-sans font-semibold text-[16px] text-slate"
                  exit={{ opacity: 0, y: -20 }}
                  initial={{ opacity: 0, y: -20 }}
                  animate={{ opacity: 1, y: 0 }}
                  transition={{ duration: 0.35, ease: "easeOut", delay: 0.1 }}
                  ref={hapticTrigger}
                  onClick={() => {
                    localStorage.setItem("hasSeenOnboarding", "true");
                    router.push("/login");
                  }}
                >
                  Skip
                </motion.button>
              )}
            </AnimatePresence>
          </div>

          <AnimatePresence mode="wait">
            <div
              className="w-full flex flex-col items-start justify-start gap-4"
              key={step}
            >
              {step === 1 && (
                <>
                  <motion.div
                    className="font-sans font-extrabold text-[44px] lg:text-[64px] md:text-[56px] text-ink max-w-sm md:max-w-2xl"
                    initial={{ opacity: 0, y: 16 }}
                    animate={{ opacity: 1, y: 0 }}
                    transition={{
                      duration: 0.35,
                      ease: "easeInOut",
                      delay: 0.2,
                    }}
                    exit={{
                      opacity: 0,
                      y: 16,
                      transition: { duration: 0.2, ease: "easeIn" },
                    }}
                  >
                    Your soil is at{" "}
                    <span className="bg-lime px-3.5 pb-1 rounded-full">
                      52%
                    </span>{" "}
                    and the pump is <span className="text-lime-text">off.</span>
                  </motion.div>
                  <motion.p
                    className="font-medium text-[16px] md:text-[20px] text-slate max-w-sm md:max-w-2xl"
                    initial={{ opacity: 0, y: 16 }}
                    animate={{ opacity: 1, y: 0 }}
                    transition={{
                      duration: 0.35,
                      ease: "easeInOut",
                      delay: 0.3,
                    }}
                    exit={{
                      opacity: 0,
                      y: 16,
                      transition: { duration: 0.2, ease: "easeIn" },
                    }}
                  >
                    EcoLink watches your soil and runs the pump for you. Sensors
                    in your field check the soil, temperature, and humidity, so
                    nothing is watered too early or too late.
                  </motion.p>
                </>
              )}

              {step === 2 && (
                <>
                  <motion.div
                    className="font-sans font-extrabold text-[44px] lg:text-[64px] md:text-[56px] text-ink max-w-sm md:max-w-2xl"
                    initial={{ opacity: 0, y: 16 }}
                    animate={{ opacity: 1, y: 0 }}
                    transition={{
                      duration: 0.35,
                      ease: "easeInOut",
                      delay: 0.2,
                    }}
                    exit={{
                      opacity: 0,
                      y: 16,
                      transition: { duration: 0.2, ease: "easeIn" },
                    }}
                  >
                    Dry at{" "}
                    <span className="bg-lime px-3.5 pb-1 rounded-full">
                      35%
                    </span>
                    ? Pump <span className="text-lime-text">on.</span> Wet at{" "}
                    <span className="bg-lime px-3.5 pb-1 rounded-full">
                      55%
                    </span>
                    ? Pump <span className="text-lime-text">off.</span>
                  </motion.div>
                  <motion.p
                    className="font-medium text-[16px] md:text-[20px] text-slate max-w-sm md:max-w-2xl"
                    initial={{ opacity: 0, y: 16 }}
                    animate={{ opacity: 1, y: 0 }}
                    transition={{
                      duration: 0.35,
                      ease: "easeInOut",
                      delay: 0.3,
                    }}
                    exit={{
                      opacity: 0,
                      y: 16,
                      transition: { duration: 0.2, ease: "easeIn" },
                    }}
                  >
                    Set once. A small controller turns the pump on when the soil
                    is dry and off when it's wet enough. Safety limits keep it
                    from running too long, so it never floods your crops.
                  </motion.p>
                </>
              )}

              {step === 3 && (
                <>
                  <motion.div
                    className="font-sans font-extrabold text-[44px] lg:text-[64px] md:text-[56px] text-ink max-w-sm md:max-w-2xl"
                    initial={{ opacity: 0, y: 16 }}
                    animate={{ opacity: 1, y: 0 }}
                    transition={{
                      duration: 0.35,
                      ease: "easeInOut",
                      delay: 0.2,
                    }}
                    exit={{
                      opacity: 0,
                      y: 16,
                      transition: { duration: 0.2, ease: "easeIn" },
                    }}
                  >
                    Every watering{" "}
                    <span className="text-lime-text">logged.</span> Every drop{" "}
                    <span className="text-lime-text">counted.</span>
                  </motion.div>
                  <motion.p
                    className="font-medium text-[16px] md:text-[20px] text-slate max-w-sm md:max-w-2xl"
                    initial={{ opacity: 0, y: 16 }}
                    animate={{ opacity: 1, y: 0 }}
                    transition={{
                      duration: 0.35,
                      ease: "easeInOut",
                      delay: 0.3,
                    }}
                    exit={{
                      opacity: 0,
                      y: 16,
                      transition: { duration: 0.2, ease: "easeIn" },
                    }}
                  >
                    A flow sensor counts the water that reaches your crops. Live
                    readings and a history of every watering are sent over Wi-Fi
                    to this app, in one place.
                  </motion.p>
                </>
              )}
            </div>
          </AnimatePresence>

          <div className="flex flex-row items-center justify-between w-full">
            <motion.div
              className="flex flex-row gap-1.5 max-w-25 min-w-25 items-center"
              initial={{ opacity: 0, y: 20 }}
              animate={{ opacity: 1, y: 0 }}
              transition={{ duration: 0.35, ease: "easeOut", delay: 0.4 }}
            >
              {pips.map((pip) => {
                const isActive = pip === step;
                const isCompleted = pip < step;

                return (
                  <motion.div
                    key={pip}
                    animate={{
                      flexGrow: isActive ? 3 : isCompleted ? 2 : 1,
                      backgroundColor: isActive ? "#0F1F17" : "#C3D0BB",
                    }}
                    transition={{ duration: 0.5, ease: [0.22, 1, 0.36, 1] }}
                    style={{ height: 6, borderRadius: 3 }}
                  />
                );
              })}
            </motion.div>
            <motion.button
              layout
              className={`p-5.5 bg-dark-card flex flex-row items-center gap-3 ${step >= 3 ? "pl-7" : ""}`}
              style={{ borderRadius: 999 }}
              onClick={() => {
                localStorage.setItem("hasSeenOnboarding", 'true')
                step >= 3 ? router.push("/login") : setStep((prev) => prev + 1);
              }}
              initial={{ opacity: 0, y: 20 }}
              animate={{ opacity: 1, y: 0 }}
              transition={{
                layout: { type: "spring", stiffness: 300, damping: 30 },
                default: { duration: 0.35, ease: "easeOut", delay: 0.5 },
              }}
              ref={hapticTrigger}
            >
              {step >= 3 && (
                <motion.div
                  layout="position"
                  className="text-nowrap font-bold text-[18px] text-white"
                  initial={{ opacity: 0 }}
                  animate={{ opacity: 1 }}
                  transition={{ duration: 0.3, ease: "easeOut", delay: 0.15 }}
                >
                  Get Started
                </motion.div>
              )}
              <motion.div layout="position" className={"w-12"}>
                <ArrowRightIcon className="text-lime" />
              </motion.div>
            </motion.button>
          </div>
        </div>
      </Page>
    </>
  );
}
