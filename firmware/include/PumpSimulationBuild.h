#pragma once

#if defined(ECOLINK_RELAY_TEST) != defined(ECOLINK_RELAY_TEST_IMAGE)
#error "Relay activation requires the isolated relay-test environment."
#endif

#if defined(ECOLINK_RELAY_TEST) && (defined(ECOLINK_PUMP_SIM) || defined(ECOLINK_AUTO_IRRIGATION_SIM) || \
    defined(ECOLINK_IRRIGATION_CONFIG_SIM) || defined(ECOLINK_PHYSICAL_BUILD) || \
    defined(ECOLINK_PHYSICAL_WIFI) || defined(ECOLINK_ENABLE_TELEMETRY))
#error "The relay-test image cannot include simulation, physical telemetry, or the normal physical build."
#endif

#if defined(ECOLINK_IRRIGATION_CONFIG_SIM) && !defined(ECOLINK_AUTO_IRRIGATION_SIM)
#error "Irrigation configuration simulation requires ECOLINK_AUTO_IRRIGATION_SIM."
#endif

#if defined(ECOLINK_AUTO_IRRIGATION_SIM) && !defined(ECOLINK_PUMP_SIM)
#error "Autonomous irrigation simulation requires ECOLINK_PUMP_SIM."
#endif

#if defined(ECOLINK_PUMP_SIM) && (defined(ECOLINK_PHYSICAL_BUILD) || defined(ECOLINK_PHYSICAL_WIFI))
#error "The pump simulator cannot be enabled in a physical build."
#endif

#if defined(ECOLINK_PUMP_SIM) && defined(ECOLINK_ENABLE_TELEMETRY)
#error "The pump simulator requires telemetry transmission to be disabled."
#endif
