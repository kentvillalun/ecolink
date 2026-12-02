// The device is offline when its last post is older than this
// (the ESP32 sends about every 10 seconds).
const OFFLINE_AFTER_SECONDS = 40;

// Online means the device posted recently. A device that never posted
// has no state yet, so it is offline.
export const isDeviceOnline = (state, now) => {
  if (!state) return false;

  const secondsSinceLastPost = (now - state.lastSeenAt) / 1000;
  return secondsSinceLastPost < OFFLINE_AFTER_SECONDS;
};
