"""Select the upstream files that Icy Island needs and record their licences.

Selection starts at the world's levels and at the file names in the engine
source, then follows every file name inside the selected text files.
Files are shipped unchanged. The manifest names the origin of each one.
"""
from fnmatch import fnmatch
from pathlib import Path
import hashlib
import re

from sources import SUPERTUX

WORLDS = ("levels/world1",)
LANGUAGES = ("de", "es", "fr", "nl", "pt")
# Played by the engine itself, not named by a level.
ENGINE_MUSIC = ("music/misc/leveldone.ogg", "music/misc/invincible.ogg", "music/misc/theme.music")
TEXT = {".stl", ".stwm", ".nut", ".sprite", ".strf", ".satc", ".music", ".stf", ".stxt", ".stcp", ".in", ".txt"}
# Other worlds and the fonts of languages that are not shipped.
SKIP = ("levels/world2/", "levels/bonus", "levels/halloween", "levels/test", "levels/christmas",
        "levels/revenge", "levels/community",
        "music/misc/christmas_theme", "music/forest/", "fonts/NotoSansCJK", "fonts/NanumBarun",
        "fonts/Dekko", "fonts/VarelaRound")
NOTICES = ("AUTHORS", "ACKNOWLEDGEMENTS.txt", "credits.stxt")
DEFAULT = "GPL, most of it also CC-BY-SA (upstream README.md)"
FONTS = {
    "fonts/Roboto-Regular.ttf": "Apache-2.0, in the font file (Google Roboto)",
}


def select(source):
    """Return the sorted data file names that the game needs."""
    data = source / "data"
    music = {path.name: path for path in data.glob("music/**/*") if path.is_file()}
    chosen, queue = set(), []

    def add(path):
        name = path.resolve().relative_to(data.resolve()).as_posix()
        if name not in chosen and not name.startswith(SKIP):
            chosen.add(name)
            queue.append(name)

    def follow(text, folder):
        for base in (folder, data):
            path = base / text.lstrip("/")
            if path.is_file():
                return add(path)
        # Old levels name music without its folder; the engine looks it up too.
        if text.endswith((".ogg", ".music")) and Path(text).name in music:
            add(music[Path(text).name])

    for path in sorted((source / "src").rglob("*.[ch]pp")):
        if "editor" in path.parts or path.name == "sound_file.cpp":
            continue
        for text in re.findall(r'"([^"\\\n]+\.\w+)"', path.read_text(errors="replace")):
            if "music/" not in text:
                follow(text, data)
    for world in WORLDS:
        for path in sorted((data / world).iterdir()):
            if path.suffix in (".stl", ".stwm", ".nut") or path.name == "info":
                add(path)
    for name in (*ENGINE_MUSIC, *NOTICES, "levels/misc/info", "levels/misc/menu.stl.in", "levels/misc/credits.stl"):
        if (data / name).is_file():
            add(data / name)
    for path in sorted((data / "scripts").glob("**/*")):
        if path.is_file():
            add(path)
    for folder in ("locale", *WORLDS):
        for language in LANGUAGES:
            path = data / folder / f"{language}.po"
            if path.is_file():
                add(path)
    while queue:
        name = queue.pop()
        path = data / name
        if path.suffix in TEXT or path.name == "info":
            for text in re.findall(r'"([^"\\\n]{1,200})\\?"', path.read_text(errors="replace")):
                follow(text, path.parent)
    return sorted(chosen)


def credits(text):
    """Read AUTHORS: {section: (general note, [(pattern, credit line)])}."""
    result = {}
    section = None
    for line in text.splitlines():
        heading = re.fullmatch(r"== (.+) ==", line.strip())
        if heading:
            section = heading[1].lower()
            result[section] = ["", []]
        elif section and line.startswith("* "):
            pattern, _, credit = line[2:].partition(" - ")
            # "sound.wav Mill1.wav from ..." has no dash after the name.
            pattern = re.sub(r"\[.*?\]", "*", pattern.split()[0])
            result[section][1].append((pattern, line[2:].strip()))
        elif section and line.startswith((" ", "\t")) and result[section][1]:
            pattern, credit = result[section][1][-1]
            result[section][1][-1] = (pattern, credit + " " + line.strip())
        elif section and line.strip():
            result[section][0] += (" " if result[section][0] else "") + line.strip()
    return result


def licence(data, name, authors):
    if name in FONTS:
        return FONTS[name]
    folder = name.split("/")[0]
    if folder == "levels" and name.endswith((".stl", ".stwm", ".stl.in")):
        found = re.search(r'\(license "([^"]+)"\)', (data / name).read_text(errors="replace"))
        if found:
            return "In the file: " + found[1]
    note, items = authors.get(folder, ["", []])
    for pattern, credit in items:
        if fnmatch(name, pattern) or fnmatch(Path(name).name, pattern):
            # Some lines only repeat the name; the note above the list applies.
            return "AUTHORS: " + (credit if " " in credit else f"{credit} - {note}")
    if note and folder == "music":
        return "AUTHORS: " + note
    if "/" not in name or folder in ("fonts", "images", "levels", "locale", "music", "particles",
                                      "scripts", "shader", "sounds", "speech"):
        return DEFAULT
    raise RuntimeError(f"No licence note for {name}")


def manifest(source, names):
    data = source / "data"
    authors = credits((data / "AUTHORS").read_text())
    files = []
    for name in names:
        content = (data / name).read_bytes()
        files.append({"path": name, "bytes": len(content),
                      "sha256": hashlib.sha256(content).hexdigest(),
                      "licence": licence(data, name, authors)})
    return {"origin": SUPERTUX.url, "commit": SUPERTUX.pin, "files": files}
