import { jwtVerify } from "jose";
import { NextResponse } from "next/server";

const secret = new TextEncoder().encode(process.env.JWT_SECRET);

async function getPayload(token) {
  if (!token) return null;

  try {
    const { payload } = await jwtVerify(token.value, secret, {
      algorithms: ["HS256"],
    });

    if (payload.role !== "FARMER") return null;

    return payload;
  } catch {
    return null;
  }
}

export async function proxy(request) {
  const token = request.cookies.get("token");
  const pathname = request.nextUrl.pathname;

  const routes = ["/history", "/overview", "/settings"];

  const isRoutes = routes.some((r) => pathname.startsWith(r));

  const payload = await getPayload(token);

  if (pathname === "/login" || pathname === "/activate") {
    if (payload) {
      return NextResponse.redirect(new URL("/overview", request.url));
    }

    const response = NextResponse.next();
    if (token) response.cookies.delete("token");
    return response;
  }

  if (isRoutes && !payload) {
    const response = NextResponse.redirect(new URL("/login", request.url));
    if (token) response.cookies.delete("token");
    return response;
  }

  return NextResponse.next();
}

export const config = {
  matcher: [
    "/login",
    "/activate",
    "/overview/:path*",
    "/history/:path*",
    "/settings/:path*",
  ],
};
