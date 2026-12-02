import * as z from "zod";

export const historyQuerySchema = z.object({
  range: z
    .enum(["today", "7d", "30d"], { error: "Invalid range" })
    .default("7d"),
});

export const idParamSchema = z.object({
  id: z.uuid({ error: "Invalid id" }),
});
