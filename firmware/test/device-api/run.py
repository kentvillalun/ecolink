"""Compile and run the device response parser without ESP32 dependencies."""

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
        executable = Path(directory) / "device_api_response_test.exe"
        subprocess.run(
            [os.environ.get("CXX", "g++"), "-std=c++11", "-Wall", "-Wextra", "-Werror",
             "-DECOLINK_PUMP_SIM", "-DECOLINK_AUTO_IRRIGATION_SIM",
             "-I", str(firmware / "src"), "-I", str(firmware / "include"),
             str(tests / "device_api_response_test.cpp"),
             str(firmware / "src/network/DeviceApiResponse.cpp"),
             str(firmware / "src/irrigation/PumpController.cpp"),
             str(firmware / "src/irrigation/AutomaticIrrigation.cpp"), "-o", str(executable)],
            env=environment, check=True,
        )
        subprocess.run([str(executable)], env=environment, check=True)


if __name__ == "__main__":
    main()
