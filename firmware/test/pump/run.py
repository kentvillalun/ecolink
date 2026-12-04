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
        executable = Path(directory) / "pump_test.exe"
        subprocess.run(
            [compiler, "-std=c++11", "-Wall", "-Wextra", "-Werror", "-DECOLINK_PUMP_SIM",
             "-I", str(tests / "mocks"), "-I", str(root / "include"), "-I", str(root / "src"),
             str(tests / "pump_test.cpp"),
             *[str(root / "src" / "irrigation" / f"{name}.cpp")
               for name in ("PumpController", "PumpOutput", "PumpSimulation")],
             "-o", str(executable)],
            check=True,
        )
        subprocess.run([str(executable)], check=True)

    for flag, expected in (
        ("ECOLINK_PHYSICAL_BUILD", "cannot be enabled in a physical build"),
        ("ECOLINK_PHYSICAL_WIFI", "cannot be enabled in a physical build"),
        ("ECOLINK_ENABLE_TELEMETRY", "requires telemetry transmission to be disabled"),
    ):
        rejected = subprocess.run(
            [compiler, "-DECOLINK_PUMP_SIM", f"-D{flag}", "-I", str(root / "include"),
             "-x", "c++", "-fsyntax-only", "-"],
            input='#include "PumpSimulationBuild.h"\n',
            text=True,
            capture_output=True,
        )
        if rejected.returncode == 0 or expected not in rejected.stderr:
            raise RuntimeError(f"Build guard did not reject {flag} as expected: {rejected.stderr}")
    print("PASS: the build guard rejects physical and telemetry-enabled pump simulation builds.")


if __name__ == "__main__":
    main()
