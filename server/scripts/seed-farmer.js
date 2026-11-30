// Usage: pnpm seed:farmer "<phone>" ["name"] ["deviceName"]
import "dotenv/config";
import crypto from "crypto";
import bcrypt from "bcryptjs";
import { prisma, disconnectDB } from "../src/config/db.js";
import { normalizePhone } from "../src/utils/phone.js";

const CODE_LENGTH = 8;
const CODE_EXPIRY_DAYS = 7;
const SALT_ROUNDS = 10;

// crypto.randomInt, not Math.random: Math.random is predictable
const generateActivationCode = (length) => {
  let code = "";
  for (let i = 0; i < length; i++) {
    code += crypto.randomInt(0, 10);
  }
  return code;
};

const run = async () => {
  const [phoneArg, nameArg, deviceNameArg] = process.argv.slice(2);

  const phoneNumber = normalizePhone(phoneArg);
  if (!phoneNumber) {
    console.error('Invalid phone number. Usage: pnpm seed:farmer "<phone>" ["name"] ["deviceName"]');
    return;
  }

  const activationCode = generateActivationCode(CODE_LENGTH);
  const deviceKey = crypto.randomBytes(32).toString("hex");

  const activationCodeHash = await bcrypt.hash(activationCode, SALT_ROUNDS);
  // SHA-256 is enough here: the key is long and random, so it cannot be guessed
  const deviceKeyHash = crypto.createHash("sha256").update(deviceKey).digest("hex");

  const activationExpiresAt = new Date(
    Date.now() + CODE_EXPIRY_DAYS * 24 * 60 * 60 * 1000,
  );

  // Nested create saves the user and device in one transaction
  await prisma.user.create({
    data: {
      phoneNumber,
      name: nameArg ?? null,
      activationCodeHash,
      activationExpiresAt,
      device: {
        create: {
          name: deviceNameArg ?? "EcoLink Device",
          deviceKeyHash,
        },
      },
    },
  });

  console.log("Farmer created. These values are shown ONCE:");
  console.log(`  Phone:           ${phoneNumber}`);
  console.log(`  Activation code: ${activationCode}  (expires in ${CODE_EXPIRY_DAYS} days)`);
  console.log(`  Device key:      ${deviceKey}`);
};

run()
  .catch((error) => {
    console.error("Could not create farmer:", error.message);
  })
  .finally(async () => {
    await disconnectDB();
  });
