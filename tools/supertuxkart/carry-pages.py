"""Preserve only previously deployed, browser-verified STK applications.

The general Labs build never substitutes a diagnostic for a game or replaces
Neverball/other applications with content from the previous release.
"""
from pathlib import Path
import shutil
import sys

REQUIRED = {
    "supertuxkart-fenix-probe": ("index.html", "driver-fast.wasm", "driver-fast.js"),
    "supertuxkart-fenix-race": ("index.html", "supertuxkart.wasm", "supertuxkart.js", "game.data",
                              "assets.js", "silk.js", "shell.js", "source.tar.gz", "asset-licenses.zip"),
}

def check(app, required):
    for name in required:
        f = app / name
        if not f.is_file() or f.stat().st_size == 0:
            raise RuntimeError(f"Incomplete previously verified app: {f}")

def link(site):
    game = site / "supertuxkart-fenix-race"
    if not game.is_dir():
        return
    check(game, REQUIRED[game.name])
    index = site / "index.html"
    text = index.read_text()
    marker = '<a href="neverball/">Neverball</a>'
    url = 'href="supertuxkart-fenix-race/"'
    if url not in text and marker in text:
        index.write_text(text.replace(marker, marker + ' · <a href="supertuxkart-fenix-race/">SuperTuxKart · FENIX</a>', 1))

if sys.argv[1] == "carry":
    previous, site = (Path(arg).resolve() for arg in sys.argv[2:])
    for name, required in REQUIRED.items():
        app = previous / name
        if not app.is_dir():
            continue
        check(app, required)
        target = site / name
        if target.exists():
            shutil.rmtree(target)
        shutil.copytree(app, target)
        print(f"Preserved verified {name}")
    link(site)
elif sys.argv[1] == "link":
    link(Path(sys.argv[2]).resolve())
else:
    raise SystemExit("carry-pages.py carry PREVIOUS SITE | link SITE")
