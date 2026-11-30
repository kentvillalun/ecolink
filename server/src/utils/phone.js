// Returns the number as +63XXXXXXXXXX, or null if it is not a valid PH mobile number
export const normalizePhone = (input) => {
  if (typeof input !== "string") return null;

  const digits = input
    .split("")
    .filter((char) => char >= "0" && char <= "9")
    .join("");

  let national = digits;
  if (digits.startsWith("63")) {
    national = digits.slice(2);
  } else if (digits.startsWith("0")) {
    national = digits.slice(1);
  }

  // A PH mobile number is 10 digits after the country code, starting with 9
  if (national.length !== 10 || !national.startsWith("9")) return null;

  return `+63${national}`;
};
