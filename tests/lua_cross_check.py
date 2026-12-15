# SPDX-FileCopyrightText: 2026 OpenAI
# SPDX-License-Identifier: GPL-3.0-or-later

"""Compile the Lua translation units against an installed Arduino ESP32 SDK."""

import argparse
from pathlib import Path
import subprocess
import tempfile

BOARDS = {
    "esp32": ("esp32", "xtensa"),
    "esp32s2": ("esp32s2", "xtensa"),
    "esp32s3": ("esp32s3", "xtensa"),
    "esp32c3": ("esp32c3", "riscv32"),
    "esp32c5": ("esp32c5", "riscv32"),
    "esp32c6": ("esp32c6", "riscv32"),
}
SOURCES = (
    "src/src/lua/lua_core.c",
    "src/src/lua/lua_vm.cpp",
    "src/src/lua/lua_device.cpp",
    "src/src/backup/backup_restore.cpp",
    "src/src/html/custom_html_generator.cpp",
    "src/main.cpp",
)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("packages", type=Path)
    parser.add_argument("boards", nargs="+", choices=BOARDS)
    parser.add_argument("--disabled", action="store_true")
    parser.add_argument("--legacy", action="store_true")
    parser.add_argument("--without-relay", action="store_true")
    parser.add_argument("--sizes", action="store_true")
    args = parser.parse_args()
    packages = args.packages.resolve()
    repo = Path(__file__).resolve().parents[1]
    arduino = packages / "framework-arduinoespressif32"

    with tempfile.TemporaryDirectory(prefix="nx-lua-cross-") as directory:
        for chip in dict.fromkeys(args.boards):
            variant, prefix = BOARDS[chip]
            sdk = packages / "framework-arduinoespressif32-libs" / chip
            tool = "toolchain-xtensa-esp-elf" if prefix == "xtensa" else "toolchain-riscv32-esp"
            binaries = packages / tool / "bin"
            paths = [
                arduino / "cores/esp32",
                arduino / "variants" / variant,
                sdk / "include/config",
                sdk / "qio_qspi/include",
                repo / "lib/supla-device/src",
                repo / "lib/Embedded_Template_Library_ETL/src",
            ]
            paths.extend(arduino / "libraries" / name / "src"
                         for name in ("EEPROM", "FS", "HTTPClient", "LittleFS",
                                      "Network", "NetworkClientSecure", "WebServer",
                                      "WiFi", "Wire"))
            includes = [flag for path in paths for flag in ("-I", str(path))]
            flags = [
                f"@{sdk}/flags/defines", "-iprefix", f"{sdk}/include/",
                f"@{sdk}/flags/includes", "-DARDUINO=10819", "-DARDUINO_ARCH_ESP32",
                "-DESP32", "-DSUPLA_BACKUP", "-DUI_LANGUAGE=pl", "-Os",
                '-DBUILD_VERSION="nx-cross-check"',
            ]
            if not args.disabled:
                flags.append("-DSUPLA_LUA")
            if not args.without_relay:
                flags.append("-DSUPLA_RELAY")
            if args.legacy:
                flags.extend(("-DSUPLA_OUTPUT_PROTECTION", "-DSUPLA_OUTPUT_CONDITIONS"))
            sources = SOURCES
            if args.legacy:
                sources += ("src/src/device/output_protection_basic.cpp",
                            "src/src/device/output_protection.cpp")
            lua_objects = []
            for source in sources:
                cpp = source.endswith(".cpp")
                driver = f"{prefix}-esp-elf-{'g++' if cpp else 'gcc'}"
                out = Path(directory) / f"{chip}-{Path(source).stem}.o"
                subprocess.run([
                    str(binaries / driver), f"@{sdk}/flags/{'cpp' if cpp else 'c'}_flags",
                    *flags, *includes, "-c", source, "-o", str(out),
                ], cwd=repo, check=True)
                if source.startswith("src/src/lua/"):
                    lua_objects.append(out)
            print(f"{chip}: {len(sources)} objects compiled", flush=True)
            if args.sizes:
                subprocess.run([str(binaries / f"{prefix}-esp-elf-size"), *lua_objects],
                               check=True)


if __name__ == "__main__":
    main()
