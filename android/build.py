#!/usr/bin/env python3
"""Makes the Android app of a Labs game from its finished browser page.

    FRAMEWORK=android-all.jar KEYSTORE_PASSWORD=... python3 android/build.py GAME KEYSTORE

GAME is a folder here with game.json, back.js and icon.cpp. Build its `web` target first.
KEYSTORE is made when it is not there. Keep it, and keep it out of the repository: a phone
only takes an update that is signed with the same key.
FRAMEWORK is an Android 14 jar: org.robolectric:android-all on Maven Central.
Also needs aapt, zipalign, apksigner and dalvik-exchange (Ubuntu packages), a JDK and Pillow.
"""
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
from PIL import Image

HERE = Path(__file__).resolve().parent
LABS = HERE.parent
BUILD = LABS / "build/android"


def run(*command):
    subprocess.run([str(part) for part in command], check=True)


def icon(name, game, res, work):
    """The hero from the game itself on one colour. Android cuts the outer third off."""
    program = work / "icon"
    run("c++", "-std=c++17", "-O2", "-I", LABS / "src", HERE / name / "icon.cpp",
        *(LABS / "src/apps" / name / part for part in game["art"]), "-o", program)
    head, pixels = subprocess.run([program], check=True, capture_output=True).stdout.split(b"\n", 1)
    hero = Image.frombytes("RGBA", tuple(map(int, head.split())), pixels)
    hero = hero.crop(hero.getchannel("A").getbbox())
    hero.thumbnail((236, 236), Image.LANCZOS)
    front = Image.new("RGBA", (432, 432))
    front.paste(hero, ((432 - hero.width) // 2, (432 - hero.height) // 2))
    for folder in ("mipmap-xxxhdpi-v4", "mipmap-anydpi-v26", "values"):
        (res / folder).mkdir(parents=True)
    front.save(res / "mipmap-xxxhdpi-v4/front.png")
    (res / "values/colors.xml").write_text(f'<resources><color name="back">{game["color"]}</color></resources>')
    (res / "mipmap-anydpi-v26/icon.xml").write_text(
        '<adaptive-icon xmlns:android="http://schemas.android.com/apk/res/android">'
        '<background android:drawable="@color/back"/><foreground android:drawable="@mipmap/front"/></adaptive-icon>')


def main():
    name, key = sys.argv[1], Path(sys.argv[2]).resolve()
    game = json.loads((HERE / name / "game.json").read_text())
    framework, password = Path(os.environ["FRAMEWORK"]).resolve(), os.environ["KEYSTORE_PASSWORD"]
    work = BUILD / name
    shutil.rmtree(work, ignore_errors=True)
    work.mkdir(parents=True)

    assets = work / "assets"
    shutil.copytree(LABS / game["web"], assets)
    shutil.copyfile(HERE / name / "back.js", assets / "back.js")
    page = (assets / "index.html").read_text()
    if page.count("</body>") != 1:
        raise SystemExit("index.html needs one </body>")
    (assets / "index.html").write_text(page.replace("</body>", '<script src="back.js"></script>\n</body>'))

    manifest = (HERE / "AndroidManifest.xml").read_text()
    for word in ("package", "label", "version", "code"):
        manifest = manifest.replace(f"@{word.upper()}@", str(game[word]))
    (work / "AndroidManifest.xml").write_text(manifest)
    icon(name, game, work / "res", work)

    classes = work / "classes"
    classes.mkdir()
    run("javac", "-nowarn", "--release", "8", "-classpath", framework, "-d", classes,
        *HERE.glob("src/**/*.java"))
    run("dalvik-exchange", "--dex", "--min-sdk-version=26", f"--output={work / 'classes.dex'}", classes)

    raw, aligned = work / "raw.apk", work / "aligned.apk"
    run("aapt", "package", "-f", "-M", work / "AndroidManifest.xml", "-S", work / "res", "-A", assets,
        "-I", framework, "-F", raw)
    subprocess.run(["aapt", "add", raw, "classes.dex"], check=True, cwd=work)
    run("zipalign", "-f", "-p", "4", raw, aligned)
    if not key.exists():
        run("keytool", "-genkeypair", "-keystore", key, "-storepass", password, "-keypass", password, "-alias", "dushi",
            "-keyalg", "RSA", "-keysize", "2048", "-validity", "10000", "-dname", "CN=Team Dushi")
    apk = BUILD / f"{game['label']}-{game['version']}.apk"
    run("apksigner", "sign", "--ks", key, "--ks-pass", "env:KEYSTORE_PASSWORD", "--out", apk, aligned)
    run("apksigner", "verify", "--verbose", apk)
    print("App:", apk)


if __name__ == "__main__":
    main()
