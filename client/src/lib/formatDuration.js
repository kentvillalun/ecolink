// 30 -> { value: 30, unit: "sec" }, 390 -> { value: 7, unit: "min" }
export const splitDuration = (seconds) => {
  if (seconds < 60) return { value: seconds, unit: "sec" };

  return { value: Math.round(seconds / 60), unit: "min" };
};

// 30 -> "30 sec", 390 -> "7 min"
export const formatDuration = (seconds) => {
  const { value, unit } = splitDuration(seconds);

  return `${value} ${unit}`;
};
