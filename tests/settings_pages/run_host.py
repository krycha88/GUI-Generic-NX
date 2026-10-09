"""Compile and run isolated C++ tests; no PlatformIO or firmware build."""
import argparse
from pathlib import Path
import os
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[2]
TESTS = Path(__file__).resolve().parent


def extract_function(source, signature):
    start = source.index(signature)
    # These selected functions have braces on separate lines at function end.
    end = source.index("\n}\n", start) + len("\n}")
    return source[start:end]


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--cxx", default=os.environ.get("CXX", "g++"))
    args = parser.parse_args()
    source = (ROOT / "src/src/html/settings_pages.cpp").read_text()
    signatures = (
        "SettingsHvacParameters* selectedHvac(", "bool isHvac(",
        "bool includes(", "void renderElement(", "void markerName(", "bool saveForm(")
    with tempfile.TemporaryDirectory(prefix="supla-settings-host-") as directory:
        directory = Path(directory)
        (directory / "settings_save.inc").write_text(
            "\n\n".join(extract_function(source, signature) for signature in signatures))
        binary = directory / ("host_tests.exe" if os.name == "nt" else "host_tests")
        subprocess.run([args.cxx, "-std=c++17", "-Wall", "-Wextra", "-Werror",
                        "-DSUPLA_SETTINGS_PAGES", "-DSUPLA_HVAC",
                        "-DARDUINO_ARCH_ESP32", "-DSUPLA_LAN_W5500",
                        "-I", str(TESTS / "stubs"),
                        "-I", str(ROOT), "-I", str(directory),
                        str(TESTS / "host_tests.cpp"), "-o", str(binary)], check=True)
        subprocess.run([str(binary)], check=True)


if __name__ == "__main__":
    main()
