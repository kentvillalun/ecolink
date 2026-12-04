"""Run the synthetic command eligibility and handoff tests."""

import os
from pathlib import Path
import subprocess
from tempfile import TemporaryDirectory


def main():
    tests = Path(__file__).resolve().parent
    firmware = tests.parents[1]
    build_dir = firmware / ".pio"
    build_dir.mkdir(exist_ok=True)
    modules = (
        "network/DeviceApiResponse.cpp", "commands/RemoteCommandLedger.cpp",
        "commands/VerifiedCommandClock.cpp", "commands/ManualCommandEligibility.cpp",
        "irrigation/PumpController.cpp", "irrigation/IrrigationConfigManager.cpp",
    )
    with TemporaryDirectory(dir=build_dir) as directory:
        environment = dict(os.environ, TEMP=directory, TMP=directory, TMPDIR=directory)
        executable = Path(directory) / "eligibility_test.exe"
        subprocess.run(
            [os.environ.get("CXX", "g++"), "-std=c++11", "-Wall", "-Wextra", "-Werror", "-pthread",
             "-I", str(firmware / "include"), "-I", str(firmware / "src"),
             str(tests / "eligibility_test.cpp"), *[str(firmware / "src" / path) for path in modules],
             "-o", str(executable)],
            env=environment, check=True,
        )
        subprocess.run([str(executable)], env=environment, check=True)


if __name__ == "__main__":
    main()
