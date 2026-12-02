import * as z from "zod";
import { normalizePhone } from "../utils/phone.js";

const MIN_PASSWORD_LENGTH = 8;
const MAX_PASSWORD_LENGTH = 72; // bcrypt ignores everything after 72 bytes

const REQUIRED = "Missing required fields";
const PASSWORD_LENGTH = `Password must be ${MIN_PASSWORD_LENGTH} to ${MAX_PASSWORD_LENGTH} characters`;

export const activateSchema = z.object({
  phoneNumber: z
    .string({ error: REQUIRED })
    .trim()
    .min(1, { error: REQUIRED })
    .refine((v) => normalizePhone(v) !== null, {
      error: "Enter a valid phone number",
    }),
  activationCode: z
    .string({ error: REQUIRED })
    .trim()
    .min(1, { error: REQUIRED }),
  password: z
    .string({ error: REQUIRED })
    .min(MIN_PASSWORD_LENGTH, { error: PASSWORD_LENGTH })
    .max(MAX_PASSWORD_LENGTH, { error: PASSWORD_LENGTH }),
});

export const updateNameSchema = z.object({
  name: z
    .string({ error: "Enter your name" })
    .trim()
    .min(1, { error: "Enter your name" })
    .max(50, { error: "Name must be 50 characters or less" }),
});

export const loginSchema = z.object({
  phoneNumber: z
    .string({ error: REQUIRED })
    .trim()
    .min(1, { error: REQUIRED })
    .refine((v) => normalizePhone(v) !== null, {
      error: "Enter a valid phone number",
    }),
  password: z.string({ error: REQUIRED }).min(1, { error: REQUIRED }),
});
