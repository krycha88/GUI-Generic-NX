"""Run with: python -m unittest discover -s tests/settings_pages -v"""
from pathlib import Path
import contextlib
import io
import re
import shutil
import subprocess
import tempfile
import unittest
from types import SimpleNamespace
from unittest.mock import patch


ROOT = Path(__file__).resolve().parents[2]
SCRIPT = ROOT / "scripts/patch_supla_device.py"
PATCHES = [ROOT / "patches" / name for name in (
    "supla-device-settings-pages.patch",
    "supla-device-unused-html.patch",
    "supla-device-beta-html.patch",
)]


class PatchScriptTests(unittest.TestCase):
    def run_script(self, codes, exists=True, unavailable=False):
        codes = list(codes)
        calls = []

        def run(args, **kwargs):
            calls.append(args)
            self.assertEqual(kwargs["cwd"], str(ROOT))
            if unavailable:
                raise OSError("git unavailable")
            self.assertTrue(codes, "Unexpected git invocation")
            return SimpleNamespace(returncode=codes.pop(0), stderr="test conflict")

        env = SimpleNamespace(subst=lambda key: str(ROOT))
        with patch("pathlib.Path.is_file", return_value=exists), \
                patch("subprocess.run", side_effect=run), \
                contextlib.redirect_stdout(io.StringIO()):
            try:
                exec(compile(SCRIPT.read_text(), str(SCRIPT), "exec"),
                     {"Import": lambda name: None, "env": env})
            finally:
                self.assertFalse(codes, "Expected git invocations were omitted")
        return calls

    def test_already_applied_does_not_write(self):
        calls = self.run_script([0, 0, 0])
        self.assertEqual(len(calls), 3)
        self.assertTrue(all("--reverse" in args and "--check" in args for args in calls))

    def test_clean_apply_order(self):
        calls = self.run_script([1, 0, 0] * 3)
        for index, path in enumerate(PATCHES):
            group = calls[index * 3:index * 3 + 3]
            self.assertTrue(all(args[-1] == str(path) for args in group))
            self.assertIn("--reverse", group[0])
            self.assertIn("--check", group[1])
            self.assertNotIn("--check", group[2])

    def test_conflict_stops(self):
        with self.assertRaisesRegex(RuntimeError, "patch conflicts"):
            self.run_script([1, 1])

    def test_later_conflict_stops_after_first_patch(self):
        with self.assertRaisesRegex(RuntimeError, "patch conflicts"):
            self.run_script([1, 0, 0, 1, 1])

    def test_missing_patch(self):
        with self.assertRaisesRegex(RuntimeError, "Missing"):
            self.run_script([], exists=False)

    def test_apply_failure(self):
        with self.assertRaisesRegex(RuntimeError, "Cannot prepare"):
            self.run_script([1, 0, 1])

    def test_git_unavailable(self):
        with self.assertRaisesRegex(RuntimeError, "git unavailable"):
            self.run_script([], unavailable=True)


@unittest.skipUnless(shutil.which("git"), "Git is required for patch integration tests")
class PatchIntegrationTests(unittest.TestCase):
    def test_reverse_reapply_and_idempotence(self):
        paths = sorted({name for path in PATCHES for name in
                        re.findall(r"^--- a/(.+)$", path.read_text(), re.M)})
        self.assertTrue(paths)
        with tempfile.TemporaryDirectory(prefix="supla-settings-test-") as directory:
            target = Path(directory)
            for name in paths:
                source = ROOT / name
                self.assertTrue(source.is_file(), name)
                destination = target / name
                destination.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(source, destination)

            def apply(path, *options):
                result = subprocess.run(
                    ["git", "apply", "--ignore-space-change", *options, str(path)],
                    cwd=target, capture_output=True, text=True)
                self.assertEqual(result.returncode, 0, path.name + "\n" + result.stderr)

            # Accept a clean library or the complete already patched library.
            probes = [subprocess.run(
                ["git", "apply", "--ignore-space-change", "--reverse", "--check", str(path)],
                cwd=target, capture_output=True).returncode == 0 for path in PATCHES]
            self.assertTrue(all(probes) or not any(probes), "Partially patched library")
            if all(probes):
                for path in reversed(PATCHES):
                    apply(path, "--reverse", "--check")
                    apply(path, "--reverse")
            baseline = {name: (target / name).read_text() for name in paths}
            for path in PATCHES:
                apply(path, "--check")
                apply(path)
            for path in PATCHES:
                apply(path, "--reverse", "--check")
            for path in reversed(PATCHES):
                apply(path, "--reverse")
            self.assertEqual(baseline, {name: (target / name).read_text() for name in paths})


if __name__ == "__main__":
    unittest.main()
