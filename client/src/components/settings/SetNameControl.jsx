"use client";

import { useState } from "react";

// The "Set name" button on the Name row.
// First tap: a small field appears to the left and the button becomes "Save".
// Second tap (or Enter): onSave(name) runs. The page decides what happens next.
export const SetNameControl = ({ onSave }) => {
  const [isEditing, setIsEditing] = useState(false);
  const [name, setName] = useState("");
  const [isSaving, setIsSaving] = useState(false);

  const handleSubmit = async (event) => {
    event.preventDefault();

    // First tap: only show the field
    if (!isEditing) {
      setIsEditing(true);
      return;
    }

    setIsSaving(true);
    await onSave(name);
    setIsSaving(false);
  };

  return (
    <form onSubmit={handleSubmit} className="flex items-center gap-2.5">
      {isEditing && (
        <input
          autoFocus
          type="text"
          aria-label="Name"
          placeholder="Your name"
          maxLength={50}
          value={name}
          onChange={(event) => setName(event.target.value)}
          className="w-32 rounded-full border border-line bg-white px-3.5 py-1.5 text-body text-ink outline-none focus:border-lime"
        />
      )}
      <button type="submit" disabled={isSaving} className="text-link disabled:opacity-50">
        {isEditing ? "Save" : "Set name"}
      </button>
    </form>
  );
};
