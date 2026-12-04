#pragma once

#if defined(ECOLINK_PUMP_SIM) && (defined(ECOLINK_PHYSICAL_BUILD) || defined(ECOLINK_PHYSICAL_WIFI))
#error "The pump simulator cannot be enabled in a physical build."
#endif

#if defined(ECOLINK_PUMP_SIM) && defined(ECOLINK_ENABLE_TELEMETRY)
#error "The pump simulator requires telemetry transmission to be disabled."
#endif
