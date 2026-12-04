"""Build and run the pump controller regression tests with host g++."""

import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory


def main():
    tests = Path(__file__).resolve().parent
    root = tests.parents[1]
    compiler = os.environ.get("CXX", "g++")
    build_dir = root / ".pio"
    build_dir.mkdir(exist_ok=True)
    with TemporaryDirectory(dir=build_dir) as directory:
        environment = dict(os.environ, TEMP=directory, TMP=directory, TMPDIR=directory)
        common = [compiler, "-std=c++11", "-Wall", "-Wextra", "-Werror", "-DECOLINK_PUMP_SIM",
                  "-I", str(tests / "mocks"), "-I", str(root / "include"), "-I", str(root / "src"),
                  str(tests / "pump_test.cpp"),
                  *[str(root / "src" / "irrigation" / f"{name}.cpp")
                    for name in ("PumpController", "PumpOutput", "PumpSimulation")]]
        executable = Path(directory) / "pump_test.exe"
        subprocess.run([*common, "-o", str(executable)], env=environment, check=True)
        subprocess.run([str(executable)], env=environment, check=True)

        executable = Path(directory) / "automatic_irrigation_test.exe"
        subprocess.run(
            [*common, "-DECOLINK_AUTO_IRRIGATION_SIM", str(tests / "automatic_irrigation_test.cpp"),
             str(root / "src" / "irrigation" / "AutomaticIrrigation.cpp"), "-o", str(executable)],
            env=environment, check=True,
        )
        subprocess.run([str(executable)], env=environment, check=True)

        pump = "ECOLINK_PUMP_SIM"
        automatic = "ECOLINK_AUTO_IRRIGATION_SIM"
        conflicts = (
            ("ECOLINK_PHYSICAL_BUILD", "cannot be enabled in a physical build"),
            ("ECOLINK_PHYSICAL_WIFI", "cannot be enabled in a physical build"),
            ("ECOLINK_ENABLE_TELEMETRY", "requires telemetry transmission to be disabled"),
        )
        cases = [([automatic], "requires ECOLINK_PUMP_SIM")]
        for conflict, expected in conflicts:
            cases.extend([([pump, conflict], expected), ([pump, automatic, conflict], expected)])
        for flags, expected in cases:
            rejected = subprocess.run(
                [compiler, *[f"-D{flag}" for flag in flags], "-I", str(root / "include"),
                 "-x", "c++", "-fsyntax-only", "-"],
                input='#include "PumpSimulationBuild.h"\n', text=True, capture_output=True,
                env=environment,
            )
            if rejected.returncode == 0 or expected not in rejected.stderr:
                raise RuntimeError(f"Build guard did not reject {flags} as expected: {rejected.stderr}")
    print("PASS: all seven prohibited build combinations were rejected.")


if __name__ == "__main__":
    main()
