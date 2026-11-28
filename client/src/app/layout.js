import { Geist, Geist_Mono, Nunito } from "next/font/google";
import "./globals.css";

const geistSans = Geist({
  variable: "--font-geist-sans",
  subsets: ["latin"],
});

const geistMono = Geist_Mono({
  variable: "--font-geist-mono",
  subsets: ["latin"],
});

const nunito = Nunito({
  variable: "--font-nunito",
  subsets: ["latin"],
  weight: ["500", "600", "700", "800"],
});

export const metadata = {
  title: "EcoLink",
  description:
    "EcoLink watches your soil and runs your pump for you. See live moisture, temperature, humidity, and every watering in one place.",
  appWebApp: {
    title: "EcoLink",
  },
};

export const viewport = {
  userScalable: false,
  viewport:
    "width=device-width, initial-scale=1, maximum-scale=1, user-scalable=no",
};

export default function RootLayout({ children }) {
  return (
    <html
      lang="en"
      className={`${geistSans.variable} ${geistMono.variable} ${nunito.variable} h-full antialiased simulator-touch`}
    >
      <body className="min-h-full flex flex-col">{children}</body>
    </html>
  );
}
