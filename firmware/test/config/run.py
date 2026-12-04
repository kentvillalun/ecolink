"""Exercise the configuration manager and simulator with host mocks."""

import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory


def main():
    tests = Path(__file__).resolve().parent
    firmware = tests.parents[1]
    build_dir = firmware / ".pio"
    build_dir.mkdir(exist_ok=True)
    compiler = os.environ.get("CXX", "g++")
    simulations = ["ECOLINK_PUMP_SIM", "ECOLINK_AUTO_IRRIGATION_SIM", "ECOLINK_IRRIGATION_CONFIG_SIM"]
    with TemporaryDirectory(dir=build_dir) as directory:
        environment = dict(os.environ, TEMP=directory, TMP=directory, TMPDIR=directory)
        executable = Path(directory) / "configuration_test.exe"
        modules = (
            "irrigation/IrrigationConfigManager", "irrigation/PumpController", "irrigation/PumpOutput",
            "irrigation/PumpSimulation", "irrigation/AutomaticIrrigation", "network/DeviceApiResponse",
            "sensors/SoilMoistureSensor", "sensors/WaterFlowSensor", "telemetry/SensorSnapshot",
        )
        subprocess.run(
            [compiler, "-std=c++11", "-Wall", "-Wextra", "-Werror", "-pthread",
             *[f"-D{flag}" for flag in simulations],
             *[f"-I{path}" for path in (tests / "mocks", firmware / "test/pump/mocks",
                                        firmware / "test/soil/mocks", firmware / "src", firmware / "include")],
             str(tests / "configuration_test.cpp"),
             *[str(firmware / "src" / f"{module}.cpp") for module in modules], "-o", str(executable)],
            env=environment, check=True,
        )
        subprocess.run([str(executable)], env=environment, check=True)

        cases = (
            ([simulations[-1]], "requires ECOLINK_AUTO_IRRIGATION_SIM"),
            ([simulations[0], simulations[-1]], "requires ECOLINK_AUTO_IRRIGATION_SIM"),
            ([*simulations, "ECOLINK_PHYSICAL_BUILD"], "cannot be enabled in a physical build"),
            ([*simulations, "ECOLINK_PHYSICAL_WIFI"], "cannot be enabled in a physical build"),
            ([*simulations, "ECOLINK_ENABLE_TELEMETRY"], "requires telemetry transmission to be disabled"),
        )
        for flags, expected in cases:
            result = subprocess.run(
                [compiler, *[f"-D{flag}" for flag in flags], "-I", str(firmware / "include"),
                 "-x", "c++", "-fsyntax-only", "-"], input='#include "PumpSimulationBuild.h"\n',
                text=True, capture_output=True, env=environment,
            )
            if result.returncode == 0 or expected not in result.stderr:
                raise RuntimeError(f"Build guard did not reject {flags}: {result.stderr}")
    print("PASS: all five prohibited configuration build combinations were rejected.")


if __name__ == "__main__":
    main()
