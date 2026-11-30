// Returns the number as +63XXXXXXXXXX, or null if it is not a valid PH mobile number
export const normalizePhone = (input) => {
  if (typeof input !== "string") return null;

  const digits = input
    .split("")
    .filter((char) => char >= "0" && char <= "9")
    .join("");

  if (digits.length !== 11 || !digits.startsWith("09")) return null;

  return `+63${digits.slice(1)}`
};
