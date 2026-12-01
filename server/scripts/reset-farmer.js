// Usage: pnpm seed:farmer "<phone>" ["name"] ["deviceName"]
import "dotenv/config";
import bcrypt from "bcryptjs";
import { prisma, disconnectDB } from "../src/config/db.js";
import { normalizePhone } from "../src/utils/phone.js";
import { generateActivationCode } from "../src/utils/generateActivationCode.js";

const CODE_LENGTH = 8;
const CODE_EXPIRY_DAYS = 7;
const SALT_ROUNDS = 10;

const run = async () => {
  const [phoneArg] = process.argv.slice(2);

  const phoneNumber = normalizePhone(phoneArg);
  if (!phoneNumber) {
    console.error('Invalid phone number. Usage: pnpm seed:farmer "<phone>"');
    return;
  }

  const farmer = await prisma.user.findUnique({
    where: { phoneNumber },
  });

  if (!farmer) {
    console.error("No farmer with that number");
    return;
  }

  const activationCode = generateActivationCode(CODE_LENGTH);

  const activationCodeHash = await bcrypt.hash(activationCode, SALT_ROUNDS);

  const activationExpiresAt = new Date(
    Date.now() + CODE_EXPIRY_DAYS * 24 * 60 * 60 * 1000,
  );

  //   Updates the user detail, remove the passwords and so on so users can reactivate their account without loading their name and device key
  await prisma.user.update({
    where: { phoneNumber, id: farmer.id },
    data: {
      passwordHash: null,
      activatedAt: null,
      failedAttempts: 0,
      activationCodeHash,
      activationExpiresAt,
    },
  });

  console.log(
    "Farmer account updated, tell them to reactivate their account. These values are shown ONCE:",
  );
  console.log(`  Phone:           ${phoneNumber}`);
  console.log(
    `  Activation code: ${activationCode}  (expires in ${CODE_EXPIRY_DAYS} days)`,
  );
};

run()
  .catch((error) => {
    console.error("Could not update farmer:", error.message);
  })
  .finally(async () => {
    await disconnectDB();
  });
