#!/usr/bin/env python3
"""FAST contract checks for the SuperTux build. No compiler, no network."""
import hashlib
import json
import pathlib
import sys
import tempfile
import unittest

ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / "tools/supertux"))
import assets  # noqa: E402
import patches  # noqa: E402
import sources  # noqa: E402

AUTHORS = """== Images ==

Most images by grumbel.

* images/background/ice*.png - Jason, CC-BY-SA

== Levels ==

In the file itself.

== Music ==

All by wansti, GPLv2+CC-by-sa.
* theme.ogg
* cave.ogg - by Someone, CC-BY-SA
"""


def tree(folder, files):
    for name, text in files.items():
        path = folder / name
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text(text)


class TestSuperTux(unittest.TestCase):
    def setUp(self):
        self.temp = tempfile.TemporaryDirectory()
        self.root = pathlib.Path(self.temp.name)

    def tearDown(self):
        self.temp.cleanup()

    def game(self, **extra):
        tree(self.root, {
            "data/AUTHORS": AUTHORS,
            "data/levels/world1/one.stl": '(license "GPL 2+ / CC-by-sa 3.0") (music "music/a/cave.music") (sprite "images/ice.sprite")',
            "data/images/ice.sprite": '(images "ice.png")',
            "data/images/ice.png": "png",
            "data/images/unused.png": "png",
            "data/music/a/cave.music": '(file "cave.ogg")',
            "data/music/a/cave.ogg": "ogg",
            "data/music/a/other.ogg": "ogg",
            "src/core.cpp": 'load("sounds/jump.wav");',
            "data/sounds/jump.wav": "wav",
            **extra,
        })
        return assets.select(self.root)

    def test_rule_1_only_needed_files_are_selected(self):
        names = set(self.game())
        self.assertIn("images/ice.png", names)
        self.assertIn("music/a/cave.ogg", names)
        self.assertIn("sounds/jump.wav", names)
        self.assertNotIn("images/unused.png", names)
        self.assertNotIn("music/a/other.ogg", names)

    def test_rule_6_every_file_has_origin_hash_and_licence(self):
        names = self.game()
        listing = assets.manifest(self.root, names)
        self.assertEqual({item["path"] for item in listing["files"]}, set(names))
        for item in listing["files"]:
            data = (self.root / "data" / item["path"]).read_bytes()
            self.assertEqual(item["sha256"], hashlib.sha256(data).hexdigest())
            self.assertTrue(item["licence"].strip(), item["path"])
        by_name = {item["path"]: item for item in listing["files"]}
        self.assertIn("Someone", by_name["music/a/cave.ogg"]["licence"])
        self.assertIn("GPL 2+", by_name["levels/world1/one.stl"]["licence"])
        self.assertEqual(listing["commit"], sources.SUPERTUX.pin)

    def test_rule_6_file_without_licence_stops_the_build(self):
        names = self.game(**{"data/odd/thing.bin": "?"})
        with self.assertRaises(RuntimeError):
            assets.manifest(self.root, names + ["odd/thing.bin"])

    def test_always_sources_are_pinned(self):
        for source in sources.ALL:
            self.assertRegex(source.pin, r"^[0-9a-f]{40}$", source.name)
        self.assertEqual(sources.POCKETOS.pin, "fac3bce1d87224370fe5f2c042545f73f8de8db7")

    def test_always_patch_drift_stops_the_build(self):
        self.assertEqual(patches.replace("abc", "b", "d"), "adc")
        for text in ("a", "bbb"):
            with self.assertRaises(RuntimeError):
                patches.replace(text, "b", "d")

    def test_rule_1_entry_points(self):
        # A link without a published app would be dead, and the other way around.
        linked = 'href="supertux/"' in (ROOT / "web/index.html").read_text()
        published = "supertux-web" in (ROOT / ".github/workflows/web.yml").read_text()
        self.assertEqual(linked, published)
        self.assertIn("supertux-web)", (ROOT / "build.sh").read_text())
        self.assertIn("test_build.py", (ROOT / "build.sh").read_text())


if __name__ == "__main__":
    unittest.main()
