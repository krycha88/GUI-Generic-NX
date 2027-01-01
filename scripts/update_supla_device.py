# SPDX-FileCopyrightText: 2026 krycha88
# SPDX-License-Identifier: GPL-3.0-or-later

from pathlib import Path
import re
import shutil
import subprocess
import tempfile


ROOT = Path(__file__).resolve().parents[1]
DEST = ROOT / "lib" / "supla-device-esp32"
UPSTREAM = "https://github.com/SUPLA/supla-device.git"


def git(directory, *args):
    return subprocess.run(
        ["git", *args], cwd=directory, check=True, stdout=subprocess.PIPE, text=True
    ).stdout.strip()


def check_hvac_storage(checkout):
    control = checkout / "src" / "supla" / "control"
    source = (control / "hvac_base.cpp").read_text(encoding="utf-8")
    header = (control / "hvac_config.h").read_text(encoding="utf-8")
    error = "HVAC storage changed. Review limit restoration in src/src/html/settings_hvac.cpp before updating."
    if not re.search(r"\bHvacStoredConfigV2\s+storeHvacConfig\s*\(", header):
        raise RuntimeError(error)
    for method, codec in (("onLoadConfig", "restoreHvacConfig"), ("persistConfiguration", "storeHvacConfig")):
        body = source.partition(f"HvacBase::{method}(")[2].partition("\n}")[0]
        key = re.search(r"\bgenerateKey\s*\(\s*\w+\s*,\s*([^)]+)\)", body)
        if not key or key.group(1).strip() != '"hvac_cfg2"' or not re.search(rf"\b{codec}\s*\(", body):
            raise RuntimeError(error)


def update():
    if DEST.resolve() != DEST or DEST.is_symlink():
        raise RuntimeError(f"Unexpected library path: {DEST}")
    if DEST.exists() and git(ROOT, "status", "--porcelain", "--ignored", "--", str(DEST)):
        raise RuntimeError(f"Local changes in {DEST}. Save them before updating.")

    with tempfile.TemporaryDirectory(dir=ROOT, prefix=".supla-esp32-") as work:
        checkout = Path(work) / "upstream"
        git(ROOT, "clone", "--quiet", "--depth", "1", "--branch", "main", "--no-tags",
            UPSTREAM, str(checkout))
        revision = git(checkout, "rev-parse", "HEAD")
        series = ROOT / "patches" / "esp32" / "series"
        patches = [str(series.parent / name) for name in series.read_text(encoding="utf-8").splitlines()
                   if name and not name.startswith("#")]
        for patch in patches:
            git(checkout, "apply", "--ignore-space-change", "-p3", patch)
        for patch in patches:
            git(checkout, "apply", "--ignore-space-change", "-p3", "--reverse", "--check", patch)

        if not (checkout / "src" / "SuplaDevice.h").is_file():
            raise RuntimeError("Missing src/SuplaDevice.h in upstream")
        check_hvac_storage(checkout)
        metadata = (checkout / "library.properties").read_text(encoding="utf-8")
        for key, value in (("name", "SuplaDeviceESP32"), ("architectures", "esp32")):
            metadata, count = re.subn(f"^{key}=.*$", f"{key}={value}", metadata,
                                      flags=re.MULTILINE)
            if count != 1:
                raise RuntimeError(f"Invalid {key} in library.properties")

        staged = Path(work + "-new")
        previous = Path(work) / "previous"
        staged.mkdir()
        try:
            shutil.copytree(checkout / "src", staged / "src")
            shutil.copyfile(checkout / "LICENSE", staged / "LICENSE")
            (staged / "library.properties").write_text(metadata, encoding="utf-8")
            if DEST.exists():
                DEST.rename(previous)
            staged.rename(DEST)
        except OSError:
            if previous.exists():
                previous.rename(DEST)
            raise
        finally:
            if staged.exists():
                staged.rename(Path(work) / "incomplete")
        print(f"SuplaDeviceESP32 updated to {revision}")


if __name__ == "__main__":
    try:
        update()
    except (OSError, RuntimeError, subprocess.CalledProcessError) as error:
        raise SystemExit(f"SuplaDeviceESP32: {error}") from error
