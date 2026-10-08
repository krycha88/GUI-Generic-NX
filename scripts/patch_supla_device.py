from pathlib import Path
import subprocess

Import("env")

project_dir = Path(env.subst("$PROJECT_DIR"))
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
        patch_path = project_dir / "patches" / patch_name
        if not patch_path.is_file():
            raise RuntimeError(f"Missing SUPLA_SETTINGS_PAGES patch: {patch_path}")
        if apply_patch(patch_path, "--reverse", "--check").returncode == 0:
            print(f"SUPLA_SETTINGS_PAGES: {patch_name} already applied")
        else:
            check = apply_patch(patch_path, "--check")
            if check.returncode != 0:
                raise RuntimeError(
                    "SUPLA_SETTINGS_PAGES patch conflicts with lib/supla-device. "
                    f"Update patches/{patch_name} for this "
                    "library version.\n" + check.stderr
                )
            result = apply_patch(patch_path)
            if result.returncode != 0:
                raise RuntimeError(result.stderr)
            print(f"SUPLA_SETTINGS_PAGES: {patch_name} applied")
except (OSError, RuntimeError) as error:
    raise RuntimeError(f"Cannot prepare lib/supla-device: {error}") from error
