#!/usr/bin/env python3
"""Build a pinned, silent upstream Neverball WASM application for Labs."""
from pathlib import Path
import argparse
import json
import os
import shutil
import subprocess
import zipfile

ROOT = Path(__file__).resolve().parents[2]
UPSTREAM = "https://github.com/Neverball/neverball.git"
PIN = "bdc84a8b77af4ae1062a9a2c689034669fc61b73"
GL4ES = "https://github.com/ptitSeb/gl4es.git"
GL_PIN = "c9895df34cd466c23bc60c2bd3db3d87e98fcbe7"
AUDIO = {".ogg", ".mp3", ".wav", ".flac", ".opus", ".mid", ".m4a", ".aac", ".mp4", ".webm", ".mod", ".xm", ".s3m", ".it"}
EXCLUDE = AUDIO | {".map", ".xcf", ".wings"}
ASSETS = (
    "back", "ball/basic-ball", "ball/snowglobe", "geom", "gui", "icon",
    "item", "lang", "lights.txt", "map-back", "map-easy", "map-medium",
    "map-hard", "map-putt", "png", "shot-easy", "shot-medium", "shot-hard",
    "shot-putt", "textures", "ttf", "sets.txt", "set-easy.txt", "set-medium.txt",
    "set-hard.txt", "courses.txt", "holes-putt.txt",
)
SPARSE = "/*\n!/data/bgm/\n!/data/snd/\n!/data/ball/octocat/\n" + "".join(
    f"!*{extension}\n" for extension in sorted(AUDIO)
)
JOBS = str(min(4, os.cpu_count() or 2))


def run(args, cwd=None, **kwargs):
    print("+", " ".join(map(str, args)), flush=True)
    subprocess.run(args, cwd=cwd, check=True, **kwargs)


def checked_out(path):
    return subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=path, text=True).strip()


def checkout(path, url, pin, sparse=None):
    if path.exists():
        if checked_out(path) != pin:
            raise RuntimeError(f"Unexpected checkout: {path}")
        return
    path.mkdir(parents=True)
    run(["git", "init", "-q"], path)
    run(["git", "remote", "add", "origin", url], path)
    run(["git", "fetch", "--depth=1", "--filter=blob:none", "origin", pin], path)
    if sparse:
        run(["git", "sparse-checkout", "init", "--no-cone"], path)
        run(["git", "sparse-checkout", "set", "--no-cone", "--stdin"], path,
            input=sparse, text=True)
    run(["git", "checkout", "--detach", pin], path)
    if checked_out(path) != pin:
        raise RuntimeError("Pin verification failed")


def replace(text, old, new):
    if text.count(old) != 1:
        raise RuntimeError(f"Upstream patch no longer matches: {old[:80]}")
    return text.replace(old, new)


def patch(source):
    js = source / "js"
    page = js / "index.html"
    html = page.read_text()
    if "PocketOS Labs adapter" not in html:
        html = replace(html, '<meta name="viewport" content="width=device-width, initial-scale=1">',
                       '<meta name="viewport" content="width=device-width, initial-scale=1, viewport-fit=cover">\n'
                       '  <meta name="apple-mobile-web-app-capable" content="yes">\n'
                       '  <meta name="apple-mobile-web-app-status-bar-style" content="black-translucent">')
        html = replace(html, "<title>Neverball</title>", "<title>PocketOS Labs · Neverball</title>")
        html = replace(html,
                       '<video src="anim.mp4" poster="anim.jpg" width="640" height="360" loop muted autoplay playsinline></video>',
                       '<img src="anim.jpg" width="640" height="360" alt="Neverball preview">')
        html = replace(html, '<span class="neverball-text">Play Neverball</span>',
                       '<span class="neverball-text">PocketOS Labs · Neverball</span>')
        html = replace(html, '<p class="is-installed:hidden">Play Neverball in your browser!</p>',
                       '<p class="is-installed:hidden">75 levels · swipe to tilt · offline assets · silent build</p>'
                       '<p><a href="../">← PocketOS Labs</a> · <a href="NOTICE.txt">Build &amp; licenses</a></p>')
        html = replace(html, '<div id="overlay">', '<div id="overlay"><a class="labs-home" href="../">LABS</a>')
        # All playable content ships in the base ZIP. Do not fetch addons or music.
        a = html.index("      installBasePackages: async function () {")
        b = html.index("      wasSmallViewportOnLaunch:", a)
        html = html[:a] + """      installBasePackages: async function () {
        this.installedPackages = "";
        this.availablePackages = "";
        this.setProgress(1.0);
      },

""" + html[b:]
        # Drop the upstream root-scoped worker; the app is hosted under /neverball/.
        html = replace(html, "if ('serviceWorker' in navigator) {\n          const registration",
                       "if (false) {\n          const registration")
        html = html.replace("'isAppInstalled'", "'pocketos-neverball-installed'")
        html = html.replace("'launchInFullscreen'", "'pocketos-neverball-fullscreen'")
        html = replace(html, '</head>', '''  <!-- PocketOS Labs adapter -->
  <style>
    body.in-game { overflow: hidden; overscroll-behavior: none; background: #000; }
    body.in-game #canvas-wrapper {
      position: fixed; inset: 0; width: 100vw; height: 100dvh;
      max-width: none; max-height: none; aspect-ratio: auto;
      margin: 0; z-index: 20; border-radius: 0; background: #000;
    }
    #canvas { touch-action: none; -webkit-user-select: none; user-select: none; }
    #overlay { display: flex; gap: 8px; align-items: center;
      top: max(8px, env(safe-area-inset-top)); right: max(8px, env(safe-area-inset-right)); }
    .labs-home { background: #101418b8; color: white; padding: 8px 12px;
      border-radius: 8px; text-decoration: none; font-size: 13px; font-weight: bold; }
  </style>
</head>''')
        page.write_text(html)
    manifest = js / "neverball.webmanifest"
    data = json.loads(manifest.read_text())
    data.update(name="PocketOS Labs · Neverball", short_name="Neverball",
                start_url="./", scope="./", display="standalone")
    manifest.write_text(json.dumps(data, indent=2) + "\n")

    # The upstream engine remains intact except for this silent audio backend.
    (source / "share/audio_emscripten.c").write_text(
        "// PocketOS Labs: silent backend; no upstream audio is downloaded or bundled.\n"
        '#include "audio.h"\n'
        "void audio_init(void) {}\n"
        "void audio_free(void) {}\n"
        "void audio_play(const char *file, float volume) {(void)file; (void)volume;}\n"
        "void audio_music_fade_to(float t, const char *file) {(void)t; (void)file;}\n"
        "void audio_music_fade_in(float t) {(void)t;}\n"
        "void audio_music_fade_out(float t) {(void)t;}\n"
        "void audio_music_stop(void) {}\n"
        "void audio_timer(float t) {(void)t;}\n"
        "void audio_volume(int s, int m) {(void)s; (void)m;}\n"
    )
    # Stop in-engine package access. No remote content required.
    main = source / "ball/main.c"
    code = main.read_text()
    if "config_set_d(CONFIG_ONLINE, 0);" not in code:
        code = replace(code, "    fetch_enable(config_get_d(CONFIG_ONLINE));",
                       "    config_set_d(CONFIG_ONLINE, 0);\n    fetch_enable(0);")
        code = replace(code, "            if (goto_level(path))\n                start_state = &st_level;",
                       "            if (goto_level(path))\n            {\n"
                       '                log_printf("PocketOS Labs: level ready\\n");\n'
                       "                start_state = &st_level;\n            }")
        main.write_text(code)
    (source / "data/sets.txt").write_text("set-easy.txt\nset-medium.txt\nset-hard.txt\n")
    (source / "data/courses.txt").write_text("holes-putt.txt\n")


def assets(root):
    for name in ASSETS:
        path = root / name
        if not path.exists():
            raise RuntimeError(f"Missing asset directory: {name}")
        yield from [path] if path.is_file() else sorted(p for p in path.rglob("*") if p.is_file())


def asset_zip(source):
    data = source / "data"
    maps = sorted(str(p.relative_to(source).with_suffix(".sol"))
                  for p in assets(data) if p.suffix == ".map"
                  and not p.name.endswith(".autosave.map"))
    run(["make", "-j" + JOBS, "CC=cc", "ENABLE_NLS=0", "ENABLE_FETCH=0", *maps], source)
    for name in maps:
        if not (source / name).is_file() or (source / name).stat().st_size == 0:
            raise RuntimeError(f"Missing compiled model: {name}")
    archive = source / "base-neverball.zip"
    with zipfile.ZipFile(archive, "w", zipfile.ZIP_DEFLATED, compresslevel=6) as out:
        for path in assets(data):
            if path.suffix.lower() not in EXCLUDE:
                out.write(path, path.relative_to(data))
    with zipfile.ZipFile(archive) as check:
        names = set(check.namelist())
        assert "gui/title.sol" in names and "map-easy/easy.sol" in names
        for set_name in ("easy", "medium", "hard"):
            levels = (data / f"set-{set_name}.txt").read_text().splitlines()
            for line in levels:
                if line.startswith("level "):
                    assert line.split()[1] in names, line
        assert not any(Path(n).suffix.lower() in AUDIO for n in names)
    print(f"Base data: {archive.stat().st_size} bytes, {len(maps)} SOL assets")


def source_zip(source, gl, output):
    with zipfile.ZipFile(output, "w", zipfile.ZIP_DEFLATED, compresslevel=6) as out:
        for base, prefix in ((source, "neverball"), (gl, "gl4es")):
            paths = subprocess.check_output(["git", "ls-files", "-z"], cwd=base).decode().split("\0")
            for name in paths:
                p = base / name
                if p.is_file() and p.suffix.lower() not in AUDIO:
                    out.write(p, f"{prefix}/{name}")
        out.write(Path(__file__), "labs/tools/neverball/build.py")
        out.write(ROOT / "doc/NEVERBALL.md", "labs/doc/NEVERBALL.md")
        out.writestr("PINS.txt", f"Neverball {PIN}\nGL4ES {GL_PIN}\nEmscripten 3.1.74\n")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", type=Path, default=ROOT / "build/web/neverball")
    parser.add_argument("--work", type=Path, default=ROOT / "build/neverball")
    parser.add_argument("--prepare-only", action="store_true", help="Patch pinned source without compilation")
    args = parser.parse_args()
    work = args.work.resolve()
    source = work / "upstream"
    gl = work / "gl4es"
    checkout(source, UPSTREAM, PIN, SPARSE)
    patch(source)
    if args.prepare_only:
        return
    for cmd in ("emcc", "emcmake", "cmake", "make"):
        if not shutil.which(cmd):
            raise RuntimeError(f"Missing {cmd}; activate Emscripten 3.1.74 first")
    checkout(gl, GL4ES, GL_PIN)
    run(["emcmake", "cmake", "-S", str(gl), "-B", str(gl / "build"),
         "-DCMAKE_BUILD_TYPE=RelWithDebInfo", "-DNOX11=ON", "-DNOEGL=ON", "-DSTATICLIB=ON"])
    run(["cmake", "--build", str(gl / "build"), "--parallel", JOBS])
    asset_zip(source)
    run(["make", "-j" + JOBS, "-f", "emscripten/ball.mk", "BUILD=release",
         "GL4ES_DIR=" + str(gl), "PACKAGE_BASE_URL=packages/", "js/neverball.js"], source)
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=True)
    for name in ("index.html", "neverball.js", "neverball.wasm", "neverball.data",
                 "neverball.webmanifest", "favicon.svg", "anim.jpg"):
        shutil.copyfile(source / "js" / name, output / name)
    shutil.copytree(source / "js/icons", output / "icons", dirs_exist_ok=True)
    shutil.copytree(source / "doc/legal", output / "licenses", dirs_exist_ok=True)
    shutil.copyfile(source / "LICENSE.md", output / "LICENSE.md")
    (output / "packages").mkdir(exist_ok=True)
    (output / "packages/available-packages.txt").write_text("")
    (output / "NOTICE.txt").write_text(
        f"PocketOS Labs Neverball browser adapter\nUpstream: {UPSTREAM}\nCommit: {PIN}\n"
        f"GL4ES: {GL4ES} @ {GL_PIN}\n"
        "Uses upstream GPL software and licensed visual assets, not FENIX.\n"
        "Silent build: no original music, sound files or movie.\n"
        "Corresponding source: neverball-source.zip. See LICENSE.md and licenses/.\n")
    source_zip(source, gl, output / "neverball-source.zip")
    for p in output.rglob("*"):
        if p.is_file() and p.stat().st_size >= 100 * 1024 * 1024:
            raise RuntimeError(f"Pages file exceeds 100 MiB: {p}")
    print("Neverball web target:", output)


if __name__ == "__main__":
    main()
