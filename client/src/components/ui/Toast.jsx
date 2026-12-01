"use client";

import { AnimatePresence, motion } from "motion/react";
import { CheckIcon, XMarkIcon } from "@heroicons/react/24/outline";

// A pill at the top of the screen: the icon on the left, the message on the right.
// The page decides when to show and hide it with `open`. It never takes taps.
export const Toast = ({ open, message, type = "success" }) => {
  const isError = type === "error";
  const Icon = isError ? XMarkIcon : CheckIcon;

  return (
    <div className="pointer-events-none fixed inset-x-0 top-[calc(env(safe-area-inset-top)+16px)] z-30 flex justify-center px-4">
      <AnimatePresence>
        {open && (
          <motion.p
            // An error is announced right away, a success politely
            role={isError ? "alert" : "status"}
            initial={{ opacity: 0, y: -24, scale: 0.9 }}
            animate={{
              opacity: 1,
              y: 0,
              scale: 1,
              transition: {
                type: "spring",
                visualDuration: 0.35,
                bounce: 0.35,
                // A fade shouldn't bounce, so it gets its own timing
                opacity: { duration: 0.2, ease: "easeOut" },
              },
            }}
            exit={{
              opacity: 0,
              y: -16,
              scale: 0.95,
              transition: { duration: 0.2, ease: "easeIn" },
            }}
            className="flex min-h-14 w-fit max-w-sm items-center gap-2 rounded-full bg-ink py-2.5 pl-2.5 pr-5 text-caption text-white shadow-nav"
          >
            <motion.span
              className="flex size-9 shrink-0 items-center justify-center rounded-full bg-white"
              initial={{ scale: 0 }}
              animate={{ scale: 1 }}
              transition={{
                type: "spring",
                visualDuration: 0.3,
                bounce: 0.5,
                delay: 0.12,
              }}
            >
              <Icon
                className={`size-5 ${isError ? "text-error" : "text-lime-text"}`}
                strokeWidth={2.5}
              />
            </motion.span>
            {message}
          </motion.p>
        )}
      </AnimatePresence>
    </div>
  );
};
