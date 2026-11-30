import { sendError, sendServerError, STATUS } from "../utils/response.js";
import { prisma } from "../config/db.js";
import jwt from "jsonwebtoken";

const authenticateFarmer = async (req, res, next) => {
  try {
    const authHeader = req.headers.authorization;

    const token = req.cookies.token || authHeader?.split(" ")[1];

    if (!token) {
      return sendError(res, STATUS.UNAUTHORIZED, "Missing or invalid token");
    }

    const decoded = jwt.verify(token, process.env.JWT_SECRET);

    const blacklisted = await prisma.blackListedToken.findUnique({
      where: { token },
    });

    if (blacklisted) {
      return sendError(res, STATUS.UNAUTHORIZED, "Invalid token");
    }

    const user = await prisma.user.findUnique({
      where: { id: decoded.id },
      select: {
        id: true,
        role: true,
      },
    });

    
    if (!user) {
      res.clearCookie("token");
      return sendError(res, STATUS.UNAUTHORIZED, "Account not found");
    }

    req.user = {
      id: user.id,
      role: user.role,
    };

    next();
  } catch (error) {
    if (error.name === "TokenExpiredError") {
      return sendError(res, STATUS.UNAUTHORIZED, "Access token expired");
    }
    if (error.name === "JsonWebTokenError") {
      return sendError(res, STATUS.UNAUTHORIZED, "Invalid token");
    }
    return sendServerError(res, "Authenticate error", error);
  }
};

export { authenticateFarmer };
