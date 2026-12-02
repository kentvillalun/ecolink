/** @type {import('next').NextConfig} */
const nextConfig = {
  /* config options here */
  cacheComponents: true,
  partialPrefetching: true,
  turbopack: {
    rules: {
      "*.css": {
        loaders: ["@tailwindcss/turbopack"],
        as: "*.css",
      },
    },
  },
  async rewrites() {
    const backendUrl =
      process.env.NODE_ENV === "development" ? "http://localhost:5001" : "https://ecolink-ptdi.onrender.com";

      return [
        { source: "/api/:path*", destination: `${backendUrl}/:path*`}
      ]
  },
};

export default nextConfig;
