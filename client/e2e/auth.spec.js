import { test, expect } from "@playwright/test";
import { execFileSync } from "node:child_process";
import path from "node:path";

const BASE_URL = "http://localhost:3000";
const SERVER_DIR = path.resolve(process.cwd(), "../server");

const PASSWORD = "e2e-test-password-123";
const ACTIVATE_ERROR =
  "Number or code is incorrect. Check the card from your provider.";
const LOGIN_ERROR = "Number or password is incorrect.";

// Fake numbers only: 0900 followed by 7 random digits
const randomPhone = () => `0900${Math.floor(1000000 + Math.random() * 9000000)}`;

// Runs the real seed script and reads the activation code from what it prints
const seedFarmer = (phone) => {
  const output = execFileSync(
    "node",
    ["scripts/seed-farmer.js", phone, "E2E Test Farmer"],
    { cwd: SERVER_DIR, encoding: "utf-8" },
  );

  const codeLine = output
    .split("\n")
    .find((line) => line.includes("Activation code:"));

  if (!codeLine) {
    throw new Error(`Seeding failed. Script output:\n${output}`);
  }

  // "  Activation code: 12345678  (expires in 7 days)" -> "12345678"
  return codeLine.split(":")[1].trim().split(" ")[0];
};

// Next.js adds its own empty role="alert" route announcer, so look only inside the form
const formAlert = (page) => page.locator("form").getByRole("alert");

// Tests run in order and share one farmer: activate first, then log in
test.describe.configure({ mode: "serial" });

let phone;
let activationCode;

test.beforeAll(() => {
  phone = randomPhone();
  activationCode = seedFarmer(phone);
});

test.beforeEach(async ({ page }) => {
  // Without this flag the pages redirect to onboarding
  await page.addInitScript(() => {
    localStorage.setItem("hasSeenOnboarding", "true");
  });
});

const fillActivateForm = async (page, { code, password, confirmPassword }) => {
  await page.goto("/activate");
  await page.getByLabel("Phone number").fill(phone);
  await page.getByLabel("Activation code").fill(code);
  await page.getByLabel("Password", { exact: true }).fill(password);
  await page.getByLabel("Confirm password").fill(confirmPassword);
  await page.getByRole("button", { name: "Activate" }).click();
};

const fillLoginForm = async (page, { phoneNumber, password }) => {
  await page.goto("/login");
  await page.getByLabel("Phone number").fill(phoneNumber);
  await page.getByLabel("Password", { exact: true }).fill(password);
  await page.getByRole("button", { name: "Log in" }).click();
};

test("activate: wrong code shows the generic error", async ({ page }) => {
  await fillActivateForm(page, {
    code: "00000000",
    password: PASSWORD,
    confirmPassword: PASSWORD,
  });

  await expect(formAlert(page)).toHaveText(ACTIVATE_ERROR);
});

test("activate: mismatched passwords are rejected", async ({ page }) => {
  await fillActivateForm(page, {
    code: activationCode,
    password: PASSWORD,
    confirmPassword: "something-else-123",
  });

  await expect(formAlert(page)).toHaveText("Passwords do not match");
});

test("activate: correct code activates and redirects to login", async ({ page }) => {
  await fillActivateForm(page, {
    code: activationCode,
    password: PASSWORD,
    confirmPassword: PASSWORD,
  });

  await expect(page.getByRole("status")).toContainText("Account activated");
  await expect(page).toHaveURL(`${BASE_URL}/login`);
});

test("activate: a used code is rejected", async ({ page }) => {
  await fillActivateForm(page, {
    code: activationCode,
    password: PASSWORD,
    confirmPassword: PASSWORD,
  });

  await expect(formAlert(page)).toHaveText(ACTIVATE_ERROR);
});

test("login: wrong password shows the generic error", async ({ page }) => {
  await fillLoginForm(page, { phoneNumber: phone, password: "wrong-password-123" });

  await expect(formAlert(page)).toHaveText(LOGIN_ERROR);
});

test("login: unknown number shows the same error", async ({ page }) => {
  await fillLoginForm(page, {
    phoneNumber: randomPhone(),
    password: PASSWORD,
  });

  await expect(formAlert(page)).toHaveText(LOGIN_ERROR);
});

test("login: correct credentials reach overview and set an httpOnly cookie", async ({
  page,
  context,
}) => {
  await fillLoginForm(page, { phoneNumber: phone, password: PASSWORD });

  await expect(page).toHaveURL(`${BASE_URL}/overview`);

  const cookies = await context.cookies();
  const tokenCookie = cookies.find((cookie) => cookie.name === "token");

  expect(tokenCookie).toBeDefined();
  expect(tokenCookie.httpOnly).toBe(true);
});
