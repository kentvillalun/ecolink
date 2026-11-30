import { Nunito } from "next/font/google";
import "./globals.css";

const nunito = Nunito({
  variable: "--font-nunito",
  subsets: ["latin"],
  weight: ["500", "600", "700", "800"],
});

export const metadata = {
  title: "EcoLink",
  description:
    "EcoLink watches your soil and runs your pump for you. See live moisture, temperature, humidity, and every watering in one place.",
  appleWebApp: {
    title: "EcoLink",
  },
};

// Zoom is turned off on purpose for now (app-like feel).
export const viewport = {
  width: "device-width",
  initialScale: 1,
  maximumScale: 1,
  userScalable: false,
};

export default function RootLayout({ children }) {
  return (
    <html
      lang="en"
      className={`${nunito.variable} h-full antialiased simulator-touch`}
    >
      <body className="min-h-full flex flex-col">{children}</body>
    </html>
  );
}
