"""Run host GPIO, serial session, and build-guard tests for the isolated relay image."""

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
    bench = ("ECOLINK_RELAY_TEST", "ECOLINK_RELAY_TEST_IMAGE")
    module_names = (
        "bench/RelayBenchMain.cpp", "bench/RelayBenchTest.cpp",
        "irrigation/PhysicalRelayOutput.cpp", "irrigation/PumpOutput.cpp",
    )
    with TemporaryDirectory(dir=build_dir) as directory:
        environment = dict(os.environ, TEMP=directory, TMP=directory, TMPDIR=directory)
        executable = Path(directory) / "relay_bench_test.exe"
        subprocess.run(
            [compiler, "-std=c++11", "-Wall", "-Wextra", "-Werror", *[f"-D{flag}" for flag in bench],
             *[f"-I{path}" for path in (tests / "mocks", firmware / "test/commands/mocks",
                                        firmware / "include", firmware / "src")],
             str(tests / "relay_bench_test.cpp"), *[str(firmware / "src" / path) for path in module_names],
             "-o", str(executable)],
            env=environment, check=True,
        )
        subprocess.run([str(executable)], env=environment, check=True)

        cases = [((flag,), "requires the isolated relay-test environment") for flag in bench]
        cases.extend(((*bench, flag), "The relay-test image cannot include") for flag in (
            "ECOLINK_PUMP_SIM", "ECOLINK_AUTO_IRRIGATION_SIM", "ECOLINK_IRRIGATION_CONFIG_SIM",
            "ECOLINK_PHYSICAL_BUILD", "ECOLINK_PHYSICAL_WIFI", "ECOLINK_ENABLE_TELEMETRY",
        ))
        for flags, expected in cases:
            result = subprocess.run(
                [compiler, *[f"-D{flag}" for flag in flags], "-I", str(firmware / "include"),
                 "-x", "c++", "-fsyntax-only", "-"],
                input='#include "PumpSimulationBuild.h"\n', text=True, capture_output=True, env=environment,
            )
            if result.returncode == 0 or expected not in result.stderr:
                raise RuntimeError(f"Relay build guard did not reject {flags}: {result.stderr}")
    print(f"PASS: all {len(cases)} prohibited relay flag combinations were rejected.")


if __name__ == "__main__":
    main()
