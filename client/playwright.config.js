import { defineConfig } from "@playwright/test";

export default defineConfig({
  testDir: "./e2e",
  workers: 1, // the tests share one farmer, so they run one at a time
  use: {
    baseURL: "http://localhost:3000",
  },
});
