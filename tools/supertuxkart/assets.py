#!/usr/bin/env python3
"""Stage a small visual-only upstream STK asset subset, not a reconstruction.

This pinned pre-release SVN revision is close to STK 1.5 but is not claimed to
be the exact release archive. No music, audio, video, or complete archive is
requested. The scope is a single original circuit and kart, plus dependencies.
"""
from concurrent.futures import ThreadPoolExecutor
from html.parser import HTMLParser
from pathlib import Path, PurePosixPath
from urllib.parse import quote, unquote
from urllib.request import urlopen, Request
import hashlib
import json
import re
import sys
import time
import xml.etree.ElementTree as ET

REV = 18618
BASE = f"https://svn.code.sf.net/p/supertuxkart/code/!svn/rvr/{REV}/stk-assets/"
TRACK = "lighthouse"
KART = "tux"
# Whitelist, not merely a blacklist. No media containers or sound/music files.
EXTS = {".png", ".jpg", ".jpeg", ".tga", ".dds", ".svg", ".spm", ".b3d",
        ".obj", ".mtl", ".xml", ".txt", ".as", ".ttf", ".otf"}
MAX_FILE = 32 * 1024 * 1024
MAX_TOTAL = 160 * 1024 * 1024
WORKERS = 8

class Links(HTMLParser):
    def __init__(self):
        super().__init__()
        self.links = []
    def handle_starttag(self, tag, attrs):
        if tag == "a":
            self.links.extend(v for k, v in attrs if k == "href")

def valid_name(s):
    s = s.removesuffix("/")
    return bool(s and s not in (".", "..") and "/" not in s and "\\" not in s
                and not any(ord(c) < 32 for c in s))

def allowed_file(rel):
    p = PurePosixPath(rel)
    if p.is_absolute() or any(not valid_name(x) for x in p.parts):
        return False
    if "music" in p.parts or "sfx" in p.parts:
        return rel == "sfx/sfx.xml"  # config metadata only
    return p.suffix.lower() in EXTS

def get(rel, cap=MAX_FILE):
    url = BASE + quote(rel, safe="/")
    for attempt in range(3):
        try:
            with urlopen(Request(url, headers={"User-Agent": "PocketOS-STK-visual-assets"}), timeout=30) as resp:
                final = resp.geturl()
                if not final.startswith(BASE):
                    raise RuntimeError(f"Unexpected redirect {final}")
                data = resp.read(cap + 1)
                if len(data) > cap:
                    raise RuntimeError(f"Size limit: {rel}")
                return data
        except (OSError, TimeoutError):
            if attempt == 2:
                raise
            time.sleep(1 + attempt)

def listing(rel):
    assert rel.endswith("/") and all(valid_name(p) for p in PurePosixPath(rel).parts)
    html = get(rel, 2 * 1024 * 1024).decode("utf-8")
    if f"Revision {REV}:" not in html:
        raise RuntimeError(f"Unexpected SVN listing: {rel}")
    parser = Links()
    parser.feed(html)
    result = []
    for link in parser.links:
        link = unquote(link)
        if valid_name(link):
            result.append(rel + link)
    return sorted(set(result))

def walk(rel):
    for path in listing(rel):
        if path.endswith("/"):
            yield from walk(path)
        elif allowed_file(path):
            yield path

def stage(root, paths):
    paths = sorted(set(paths))
    if any(not allowed_file(p) for p in paths):
        raise RuntimeError("Asset whitelist check failed")
    def fetch(rel):
        path = root / rel
        if not path.exists():
            path.parent.mkdir(parents=True, exist_ok=True)
            data = get(rel)
            tmp = path.with_suffix(path.suffix + ".part")
            tmp.write_bytes(data)
            tmp.replace(path)
        return rel, path.stat().st_size
    with ThreadPoolExecutor(max_workers=WORKERS) as pool:
        for index, (rel, size) in enumerate(pool.map(fetch, paths)):
            if index % 20 == 0:
                print(f"{index+1}/{len(paths)} {rel}", flush=True)

def main(root, source, plan=False):
    root.mkdir(parents=True, exist_ok=True)
    # First the track scene XML provides the actual library dependency names.
    dependencies = set()
    scene = get(f"tracks/{TRACK}/scene.xml")
    dependencies.update(el.get("name") for el in ET.fromstring(scene).iter("library"))
    if any(not valid_name(x) or not x.startswith(("stklib_", "gfx_")) for x in dependencies):
        raise RuntimeError("Unexpected library name")
    paths = {"licenses.txt", "sfx/sfx.xml"}
    for subdir in (f"tracks/{TRACK}/", f"karts/{KART}/", "models/"):
        paths.update(walk(subdir))
    done = set()
    while dependencies - done:
        name = sorted(dependencies - done)[0]
        done.add(name)
        lib_paths = set(walk(f"library/{name}/"))
        paths.update(lib_paths)
        for rel in lib_paths:
            if PurePosixPath(rel).name in {"scene.xml", "library.xml", "node.xml"}:
                for el in ET.fromstring(get(rel)).iter("library"):
                    dep = el.get("name")
                    if not dep or not valid_name(dep) or not dep.startswith(("stklib_", "gfx_")):
                        raise RuntimeError("Unexpected recursive library name")
                    dependencies.add(dep)
    print(f"SVN r{REV}: {len(paths)} initial files, {len(done)} library nodes", flush=True)
    if plan:
        print(json.dumps({"revision":REV,"track":TRACK,"kart":KART,"libraries":sorted(done),"initial_files":sorted(paths)},indent=2))
        return
    stage(root, paths)
    # Match shared texture basenames in original model/scene/material data
    # and compiled game source. No whole texture tree or texture archive.
    textures = list(walk("textures/"))
    by_name = {}
    for rel in textures:
        by_name.setdefault(PurePosixPath(rel).name.lower(), []).append(rel)
    names = [name for name in by_name if Path(name).suffix.lower() != ".txt"]
    pattern = re.compile(b"|".join(re.escape(n.encode()) for n in sorted(names,key=len,reverse=True)), re.I)
    refs = set()
    def scan(path):
        data = path.read_bytes()
        for match in pattern.finditer(data):
            try:
                refs.add(match.group().decode().lower())
            except UnicodeDecodeError:
                continue
    for rel in paths:
        if Path(rel).suffix.lower() in {".spm",".b3d",".obj",".mtl",".xml",".as"}:
            scan(root / rel)
    for folder in (source / "src", source / "data"):
        if folder.is_dir():
            for path in folder.rglob("*"):
                if path.is_file() and path.suffix.lower() in {".h",".hpp",".cpp",".xml",".stkgui",".as"}:
                    scan(path)
    # Item icons are assembled by name at runtime, so literal scanning cannot
    # discover them. Keep these seven original HUD textures in the manifest.
    hud_icons = {"icon-bonus-box.png", "icon-banana.png", "icon-nitro-big.png",
                 "icon-nitro-small.png", "icon-bubblegum.png", "icon-bubblegum-nolok.png",
                 "icon-easter-egg.png"}
    if not hud_icons <= by_name.keys():
        raise RuntimeError("Pinned upstream item icons are missing")
    refs.update(hud_icons)
    chosen = {rel for name in refs for rel in by_name[name]}
    chosen.update(rel for rel in textures if Path(rel).suffix.lower() == ".txt")
    print(f"Referenced shared textures: {len(chosen)}", flush=True)
    stage(root, chosen)
    paths.update(chosen)
    manifest = []
    size = 0
    for rel in sorted(paths):
        path = root / rel
        data = path.read_bytes()
        size += len(data)
        if size > MAX_TOTAL:
            raise RuntimeError("Asset budget exceeded")
        manifest.append({"path":rel,"source":BASE+quote(rel,safe="/"),
                         "bytes":len(data),"sha256":hashlib.sha256(data).hexdigest()})
    for sub in ("music","sfx","textures/skybox","library"):
        (root/sub).mkdir(parents=True,exist_ok=True)
    # Empty music directory; no existing composition, MIDI or recording.
    assert not list((root/"music").iterdir())
    (root/"visual-assets-manifest.json").write_text(json.dumps({
        "revision":REV,"track":TRACK,"kart":KART,"total_bytes":size,"files":manifest
    },indent=2))
    print(f"Visual-only staged data: {size/1024/1024:.1f} MiB ({len(manifest)} files)",flush=True)

if __name__ == "__main__":
    if len(sys.argv) not in (3,4):
        raise SystemExit("assets.py DATA_DIRECTORY STK_SOURCE [--plan]")
    main(Path(sys.argv[1]),Path(sys.argv[2]),len(sys.argv)==4 and sys.argv[3]=="--plan")
