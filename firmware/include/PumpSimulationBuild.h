#pragma once

#if defined(ECOLINK_AUTO_IRRIGATION_SIM) && !defined(ECOLINK_PUMP_SIM)
#error "Autonomous irrigation simulation requires ECOLINK_PUMP_SIM."
#endif

#if defined(ECOLINK_PUMP_SIM) && (defined(ECOLINK_PHYSICAL_BUILD) || defined(ECOLINK_PHYSICAL_WIFI))
#error "The pump simulator cannot be enabled in a physical build."
#endif

#if defined(ECOLINK_PUMP_SIM) && defined(ECOLINK_ENABLE_TELEMETRY)
#error "The pump simulator requires telemetry transmission to be disabled."
#endif
