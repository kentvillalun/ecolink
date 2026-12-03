<!-- Put the four screenshots in docs/screenshots/ and keep these paths, or replace them with your own links -->
<p align="center">
  <img src="docs/screenshots/home.png" width="23%" alt="Home" />
  <img src="docs/screenshots/history.png" width="23%" alt="History" />
  <img src="docs/screenshots/detail.png" width="23%" alt="Watering detail" />
  <img src="docs/screenshots/settings.png" width="23%" alt="Settings" />
</p>

# EcoLink: IoT Water Reuse and Smart Irrigation System

A web dashboard and IoT system that waters plants automatically, tracks how much water is used, and lets farmers monitor and control irrigation from their phone.

---

## ✅ What it does

- Reads soil moisture, temperature, and humidity from an ESP32 and shows them live on a dashboard
- Switches a 12V pump automatically when the soil is dry and stops when it is wet enough (separate on and off thresholds)
- Protects the pump with a runtime limit and a cooldown between waterings
- Measures the water delivered with a flow sensor and tracks water usage
- Keeps a history of every watering (when, how long, how many liters, why it stopped)
- Lets the farmer start a watering manually with "Water now"
- Raises an alert when the pump is paused for hitting its runtime limit
- Shows when the device or the phone goes offline

---

## 💡 Why we built it

This is the final project for ITE5 (IT Elective 5). It was built by two student groups, EcoAid and Agrilink, that merged to share hardware costs. Small farms, home gardens, and student-built setups often water by guesswork. EcoLink waters only when the soil needs it and shows exactly how much water was used.

As the software lead, I built the dashboard, backend, and the device-to-server data flow, focusing on:
- Designing the screens in Figma and building them as a responsive Next.js app
- Building the Express API and database for readings, events, alerts, and accounts
- Defining how the ESP32 and the server talk to each other, documented in `docs/device-api.md`
- Writing a device simulator so the whole system can be tested without hardware

The firmware and hardware assembly were done together with my teammates.

---

## 🛠 Tech used

<div align="left">
  <img src="https://cdn.jsdelivr.net/gh/devicons/devicon/icons/nextjs/nextjs-original.svg" height="40" alt="nextjs logo"  />
  <img width="12" />
  <img src="https://cdn.jsdelivr.net/gh/devicons/devicon/icons/react/react-original.svg" height="40" alt="react logo"  />
  <img width="12" />
  <img src="https://cdn.simpleicons.org/tailwindcss/06B6D4" height="40" alt="tailwindcss logo"  />
  <img width="12" />
  <img src="https://cdn.jsdelivr.net/gh/devicons/devicon/icons/nodejs/nodejs-original.svg" height="40" alt="nodejs logo"  />
  <img width="12" />
  <img src="https://cdn.jsdelivr.net/gh/devicons/devicon/icons/express/express-original.svg" height="40" alt="express logo"  />
  <img width="12" />
  <img src="https://cdn.jsdelivr.net/gh/devicons/devicon/icons/postgresql/postgresql-original.svg" height="40" alt="postgresql logo"  />
  <img width="12" />
  <img src="https://cdn.jsdelivr.net/gh/devicons/devicon/icons/prisma/prisma-original.svg" height="40" alt="prisma logo"  />
  <img width="12" />
  <img src="https://cdn.jsdelivr.net/gh/devicons/devicon/icons/arduino/arduino-original.svg" height="40" alt="arduino logo"  />
  <img width="12" />
  <img src="https://cdn.jsdelivr.net/gh/devicons/devicon/icons/figma/figma-original.svg" height="40" alt="figma logo"  />
  <img width="12" />
  <img src="https://cdn.simpleicons.org/render/46E3B7" height="40" alt="render logo"  />
  <img width="12" />
</div>

---

## 🔌 Hardware

- **ESP32** (38-pin, Type-C): the controller that reads the sensors, runs the pump logic, and sends data over Wi-Fi
- **Capacitive soil moisture sensor:** measures how dry or wet the soil is
- **DHT22:** measures air temperature and humidity
- **YF-S201 flow sensor:** counts the water delivered to calculate liters
- **Relay module (10A, 5V coil):** switches the pump on and off
- **12V DC diaphragm pump** with a 12V power supply
- **LM2596 buck converter:** steps 12V down to 5V for the ESP32 and sensors
- **Water tank, pot, tubing, and drip emitters:** the miniature irrigation setup

---

## 🧩 Challenges solved

- Keeping the pump safe even with no Wi-Fi: the ESP32 makes every pump decision itself, and the server only receives reports
- Making sure a watering is never recorded twice or lost: each event has a device-made ID, and the ESP32 keeps it and retries until the server confirms
- Sending a manual "Water now" without WebSockets: the server holds one short-lived command that the ESP32 picks up in its next readings response, and the ESP32 can refuse it
- Detecting an offline device from missing updates instead of a live connection
- Keeping login working on phones: the API is reached through the frontend (a rewrite), so the cookie stays first-party
- Testing the full flow without hardware, using a simulator that follows the same rules as the real device
- Keeping the UI simple enough for farmers while still showing live data, history, and alerts

---

<!-- Replace PASTE-LIVE-URL-HERE with your deployed frontend URL -->
<a href="https://ecolinkapp.vercel.app" target="_blank"> <img src="https://img.shields.io/static/v1?message=Live%20Demo&logo=vercel&label=&color=000000&logoColor=white&labelColor=&style=for-the-badge" height="40" alt="live demo logo" /> </a>
