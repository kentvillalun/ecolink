"""Run the command ledger, NVS adapter, and non-actuating GPIO host tests."""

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
    suites = (
        ("ledger_test", (), ("commands/RemoteCommandLedger.cpp", "network/DeviceApiResponse.cpp",
                             "irrigation/PumpController.cpp")),
        ("nvs_storage_test", (), ("commands/NvsCommandStorage.cpp",)),
        ("gpio_test", (), ("irrigation/PumpOutput.cpp",)),
        ("gpio_test", ("ECOLINK_PHYSICAL_BUILD", "ECOLINK_PHYSICAL_WIFI"), ("irrigation/PumpOutput.cpp",)),
        ("gpio_test", ("ECOLINK_PHYSICAL_BUILD", "ECOLINK_PHYSICAL_WIFI", "ECOLINK_ENABLE_TELEMETRY"),
         ("irrigation/PumpOutput.cpp",)),
    )
    with TemporaryDirectory(dir=build_dir) as directory:
        environment = dict(os.environ, TEMP=directory, TMP=directory, TMPDIR=directory)
        for index, (name, flags, sources) in enumerate(suites):
            executable = Path(directory) / f"{name}_{index}.exe"
            subprocess.run(
                [compiler, "-std=c++11", "-Wall", "-Wextra", "-Werror", *[f"-D{flag}" for flag in flags],
                 *[f"-I{path}" for path in (tests / "mocks", firmware / "include", firmware / "src")],
                 str(tests / f"{name}.cpp"), *[str(firmware / "src" / path) for path in sources],
                 "-o", str(executable)],
                env=environment, check=True,
            )
            subprocess.run([str(executable)], env=environment, check=True)


if __name__ == "__main__":
    main()
