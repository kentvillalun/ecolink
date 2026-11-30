export const STATUS = {
  OK: 200,
  BAD_REQUEST: 400,
  UNAUTHORIZED: 401,
  FORBIDDEN: 403,
  NOT_FOUND: 404,
  TOO_MANY_REQUESTS: 429,
  SERVER_ERROR: 500,
};

export const sendSuccess = (res, status, body = {}) => {
  return res.status(status).json({ status: "success", ...body });
};

export const sendError = (res, status, message) => {
  return res.status(status).json({ error: message });
};

// The real error stays in the server log; the client only gets a generic message
export const sendServerError = (res, context, error) => {
  console.error(`${context}:`, error);
  return sendError(res, STATUS.SERVER_ERROR, "Something went wrong");
};
