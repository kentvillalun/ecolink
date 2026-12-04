"""Check the two board soil profiles and invalid telemetry with host g++."""

import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory


def main():
    tests = Path(__file__).resolve().parent
    firmware = tests.parents[1]
    build_dir = firmware / ".pio"
    build_dir.mkdir(exist_ok=True)
    with TemporaryDirectory(dir=build_dir) as directory:
        environment = dict(os.environ, TEMP=directory, TMP=directory, TMPDIR=directory)
        executable = Path(directory) / "soil_calibration_test.exe"
        for profile_flags in ([], ["-DECOLINK_PHYSICAL_BUILD"]):
            subprocess.run(
                [os.environ.get("CXX", "g++"), "-std=c++11", "-Wall", "-Wextra", "-Werror",
                 *profile_flags, "-I", str(tests / "mocks"), "-I", str(firmware / "include"),
                 "-I", str(firmware / "src"), str(tests / "soil_calibration_test.cpp"),
                 str(firmware / "src/sensors/SoilMoistureSensor.cpp"),
                 str(firmware / "src/telemetry/SensorSnapshot.cpp"),
                 str(firmware / "src/telemetry/TelemetryPreview.cpp"), "-o", str(executable)],
                env=environment, check=True,
            )
            subprocess.run([str(executable)], env=environment, check=True)


if __name__ == "__main__":
    main()
