"""Run the pump snapshot and mocked telemetry worker tests on the host."""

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
    soil_mocks = firmware / "test/soil/mocks"
    with TemporaryDirectory(dir=build_dir) as directory:
        workspace = Path(directory)
        environment = dict(os.environ, TEMP=directory, TMP=directory, TMPDIR=directory)
        (workspace / "TelemetryCredentials.local.h").write_text(
            """#pragma once
namespace TelemetryCredentials {
constexpr bool enabled = true;
constexpr char host[] = "fixture.invalid";
constexpr unsigned short port = 8765;
constexpr bool https = false;
constexpr bool allowPlainHttpForTest = true;
constexpr char deviceKey[] = "disposable-worker-fixture";
constexpr char trustedCaPem[] = "";
constexpr char ntpServer[] = "";
}
""", encoding="ascii",
        )
        telemetry_sources = ["telemetry/SensorSnapshot.cpp", "telemetry/TelemetryPreview.cpp"]
        suites = (
            ("snapshot_test", [], [soil_mocks], ["irrigation/PumpController.cpp"]),
            ("worker_test", ["-DECOLINK_ENABLE_TELEMETRY", "-pthread"],
             [tests / "mocks", soil_mocks], ["network/TelemetryPublisher.cpp"]),
        )
        for name, flags, includes, sources in suites:
            executable = workspace / f"{name}.exe"
            subprocess.run(
                [compiler, "-std=c++11", "-Wall", "-Wextra", "-Werror", *flags,
                 *[f"-I{path}" for path in (workspace, *includes, firmware / "include", firmware / "src")],
                 str(tests / f"{name}.cpp"),
                 *[str(firmware / "src" / path) for path in [*telemetry_sources, *sources]],
                 "-o", str(executable)],
                env=environment, check=True,
            )
            subprocess.run([str(executable)], env=environment, check=True)


if __name__ == "__main__":
    main()
