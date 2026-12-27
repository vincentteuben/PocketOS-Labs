#!/usr/bin/env python3
"""FAST checks for the isolated Neverball build wrapper."""
import importlib.util
import pathlib
import tempfile
import unittest
import zipfile

root = pathlib.Path(__file__).resolve().parents[2]
spec = importlib.util.spec_from_file_location("build", root / "tools/neverball/build.py")
build = importlib.util.module_from_spec(spec)
spec.loader.exec_module(build)


class TestNeverball(unittest.TestCase):
    def test_pins_and_media_exclusion(self):
        self.assertRegex(build.PIN, r"^[0-9a-f]{40}$")
        self.assertRegex(build.GL_PIN, r"^[0-9a-f]{40}$")
        for ext in build.AUDIO:
            self.assertIn("!*" + ext + "\n", build.SPARSE)
            self.assertIn(ext, build.EXCLUDE)
        self.assertNotIn("bgm", build.ASSETS)
        self.assertNotIn("snd", build.ASSETS)
        self.assertNotIn("ball/octocat", build.ASSETS)

    def test_patch_drift_fails_closed(self):
        self.assertEqual(build.replace("abc", "b", "d"), "adc")
        for source in ("a", "bbb"):
            with self.assertRaises(RuntimeError):
                build.replace(source, "b", "d")

    def test_entry_points(self):
        self.assertIn('href="neverball/"', (root / "web/index.html").read_text())
        self.assertIn("neverball-web)", (root / "build.sh").read_text())
        self.assertIn("sh build.sh neverball-web", (root / ".github/workflows/web.yml").read_text())


if __name__ == "__main__":
    unittest.main()
