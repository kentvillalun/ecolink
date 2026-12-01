import { API_BASE_URL } from "./config";

// Several requests can fail with 401 at the same time. React only once.
let isHandling = false;

// Called when the backend answers 401 (token expired, invalid, blacklisted, or
// the account no longer exists). The cookie is httpOnly, so JavaScript cannot
// delete it: we ask the logout endpoint to clear it, then go to /login.
export const handleUnauthorized = async () => {
  if (typeof window === "undefined") return;
  if (window.location.pathname === "/login") return;
  if (isHandling) return;
  isHandling = true;

  try {
    await fetch(`${API_BASE_URL}/auth/logout`, {
      method: "POST",
      credentials: "include",
    });
  } catch {
    // Backend unreachable. proxy.js still rejects expired or tampered cookies.
  }

  // Full page load: clears all React state, and "replace" keeps the broken
  // page out of the Back history.
  window.location.replace("/login");
};
