import * as z from "zod";

const MIN_PASSWORD_LENGTH = 8;
const MAX_PASSWORD_LENGTH = 72; // bcrypt ignores everything after 72 bytes

const REQUIRED = "Missing required fields";
const PASSWORD_LENGTH = `Password must be ${MIN_PASSWORD_LENGTH} to ${MAX_PASSWORD_LENGTH} characters`;

export const activateSchema = z
  .object({
    phoneNumber: z.string({ error: REQUIRED }).trim().min(1, { error: REQUIRED }),
    activationCode: z.string({ error: REQUIRED }).trim().min(1, { error: REQUIRED }),
    // No trim on passwords: spaces can be part of a real password
    password: z
      .string({ error: REQUIRED })
      .min(MIN_PASSWORD_LENGTH, { error: PASSWORD_LENGTH })
      .max(MAX_PASSWORD_LENGTH, { error: PASSWORD_LENGTH }),
    confirmPassword: z.string({ error: REQUIRED }).min(1, { error: REQUIRED }),
  })
  .refine((data) => data.password === data.confirmPassword, {
    error: "Passwords do not match",
    path: ["confirmPassword"],
  });

export const loginSchema = z.object({
  phoneNumber: z.string({ error: REQUIRED }).trim().min(1, { error: REQUIRED }),
  password: z.string({ error: REQUIRED }).min(1, { error: REQUIRED }),
});
