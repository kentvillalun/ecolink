"use client";

import { useEffect, useRef, useState } from "react";
import { CheckIcon, ChevronDownIcon } from "@heroicons/react/24/solid";
import { Pill } from "@/components/ui/Pill";

// A small menu for picking one option. The button looks like a Pill (tone is a Pill tone)
// and the menu opens right under it.
// options: [{ value: "7d", label: "Last 7 days" }, ...]
// Keep the menu short if it sits inside a Card: a Card clips what goes past its edge.
export const Dropdown = ({ value, options, onChange, ariaLabel, tone = "glass" }) => {
  const [open, setOpen] = useState(false);
  const wrapperRef = useRef(null);
  const selected = options.find((option) => option.value === value);

  // While the menu is open, a tap outside it or the Escape key closes it
  useEffect(() => {
    if (!open) return;

    const handlePointerDown = (event) => {
      if (!wrapperRef.current.contains(event.target)) setOpen(false);
    };
    const handleKeyDown = (event) => {
      if (event.key === "Escape") setOpen(false);
    };

    document.addEventListener("pointerdown", handlePointerDown);
    document.addEventListener("keydown", handleKeyDown);

    return () => {
      document.removeEventListener("pointerdown", handlePointerDown);
      document.removeEventListener("keydown", handleKeyDown);
    };
  }, [open]);

  const handleSelect = (optionValue) => {
    onChange(optionValue);
    setOpen(false);
  };

  return (
    <div ref={wrapperRef} className="relative">
      <button
        type="button"
        aria-label={ariaLabel}
        aria-haspopup="listbox"
        aria-expanded={open}
        onClick={() => setOpen(!open)}
      >
        <Pill tone={tone}>
          {selected.label}
          <ChevronDownIcon
            className={`-ml-1 size-3.5 transition-transform ${open ? "rotate-180" : ""}`}
          />
        </Pill>
      </button>

      {open && (
        <ul
          role="listbox"
          aria-label={ariaLabel}
          className="absolute top-full right-0 z-10 mt-2 min-w-40 rounded-card bg-white p-1.5 shadow-nav"
        >
          {options.map((option) => {
            const isSelected = option.value === value;

            return (
              <li key={option.value} role="option" aria-selected={isSelected}>
                <button
                  type="button"
                  onClick={() => handleSelect(option.value)}
                  className={`flex w-full items-center justify-between gap-3 rounded-full px-3.5 py-2 text-row hover:bg-lime-soft ${isSelected ? "text-lime-text" : "text-ink"}`}
                >
                  {option.label}
                  {isSelected && <CheckIcon className="size-4" />}
                </button>
              </li>
            );
          })}
        </ul>
      )}
    </div>
  );
};
