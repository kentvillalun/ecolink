import crypto from "crypto";

export const generateActivationCode = (length) => {
  let code = "";
  for (let i = 0; i < length; i++) {
    code += crypto.randomInt(0, 10);
  }
  return code;
};