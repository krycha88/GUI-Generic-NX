from pathlib import Path
import subprocess

Import("env")

project_dir = Path(env.subst("$PROJECT_DIR"))
esp32 = env["PIOPLATFORM"] == "espressif32"
architecture = "esp32" if esp32 else "esp8266"
library = "supla-device-esp32" if esp32 else "supla-device"
ignored = "SuplaDevice" if esp32 else "SuplaDeviceESP32"
env.GetProjectConfig().set("env:" + env["PIOENV"], "lib_ignore",
                           [*env.GetProjectOption("lib_ignore", []), ignored])

if not (project_dir / "lib" / library / "src" / "SuplaDevice.h").is_file():
    raise RuntimeError(f"Missing lib/{library} for {architecture}")


def check_firmware_size(source, target, env):
    size = Path(str(target[0])).stat().st_size
    limit = 693888
    if size > limit:
        print(f"ESP8266 firmware.bin: {size} bytes, limit {limit}, exceeded by {size - limit} bytes")
        return 1
    return 0


if env["PIOENV"] == "GUI-Generic-NX-ESP8266-1MB-HashBuilder":
    env.AddPostAction("$BUILD_DIR/firmware.bin", check_firmware_size)

if esp32:
    series = project_dir / "patches" / "esp32" / "series"
    patch_names = [name for name in series.read_text(encoding="utf-8").splitlines()
                   if name and not name.startswith("#")]
else:
    patch_names = (
        "supla-device-settings-pages.patch",
        "supla-device-unused-html.patch",
        "supla-device-beta-html.patch",
    )


def apply_patch(patch_path, *options):
    return subprocess.run(
        ["git", "apply", "--ignore-space-change", *options, str(patch_path)],
        cwd=str(project_dir),
        capture_output=True,
        text=True,
    )


try:
    for patch_name in patch_names:
        patch_path = project_dir / "patches" / architecture / patch_name
        if not patch_path.is_file():
            raise RuntimeError(f"Missing Settings pages patch: {patch_path}")
        if apply_patch(patch_path, "--reverse", "--check").returncode == 0:
            print(f"Settings pages: {patch_name} already applied")
        else:
            check = apply_patch(patch_path, "--check")
            if check.returncode != 0:
                raise RuntimeError(
                    f"Settings pages patch conflicts with lib/{library}. "
                    f"Update patches/{architecture}/{patch_name} for this "
                    "library version.\n" + check.stderr
                )
            result = apply_patch(patch_path)
            if result.returncode != 0:
                raise RuntimeError(result.stderr)
            print(f"Settings pages: {patch_name} applied")
except (OSError, RuntimeError) as error:
    raise RuntimeError(f"Cannot prepare lib/{library}: {error}") from error
