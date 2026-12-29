"""Run an app's existing gates; package only its tested release paths."""
import argparse
import os
from pathlib import Path
import shutil
import subprocess
from registry import APPS, ROOT_FILES
from package import seal

ROOT = Path(__file__).resolve().parents[2]

def run(*args, env=None):
    subprocess.run(args,cwd=ROOT,check=True,env={**os.environ, **(env or {})})

def copy(src, dest):
    src, dest = ROOT/src, Path(dest)
    if src.is_dir():
        shutil.copytree(src,dest)
    else:
        dest.parent.mkdir(parents=True,exist_ok=True)
        shutil.copy2(src,dest)

def node(script, webkit=False):
    run("node",script,env={"BROWSER":"webkit" if webkit else "chromium"})

def arcade(app, dest):
    run("sh","build.sh",app+"-fast")
    run("sh","build.sh",app+"-web")
    if app=="casibari":
        node("tests/casibari_web_test.cjs")
        node("tests/casibari_web_test.cjs",True)
    else:
        node("tests/yuana/browser_test.js")
    # Existing shared iPad/Silk test, but with only this app selected.
    build=ROOT/"build/web"/app
    if build.exists(): shutil.rmtree(build)
    copy(Path("build")/app/"web",build)
    run("node","tests/arcade_web_test.cjs",env={"LABS_ARCADE_APP":app})
    copy(Path("build")/app/"web",dest/app)

def build(app, dest):
    if app=="doom":
        run("c++","-std=c++17","-Wall","-Wextra","-Werror","-pedantic","-pthread",
            "tests/bridge_test.cpp","src/apps/doomlab/bridge.cpp","-o","/tmp/labs-bridge-fast")
        run("/tmp/labs-bridge-fast")
        for script in ("web/audio.js","web/app.js","web/iwad.js"):run("node","--check",script)
        run("python3","tools/shareware.py")
        for script in ("tests/wad_cache_test.cjs","tests/web_audio_test.cjs"):
            node(script)
        run("python3","tools/build_web.py")
        # Follow the existing data-free Miniwad fixture acceptance.
        run("curl","-fsSL","--retry","3","https://raw.githubusercontent.com/NilFoundation/zkllvm-doom/6c1f0dee18c9bf62ad6c866899226a56af2f70dd/miniwad.wad","-o","/tmp/labs-miniwad.wad")
        assert subprocess.check_output(["git","hash-object","/tmp/labs-miniwad.wad"],text=True).strip()=="58a8847775cc6ec2c81e5a3dfc4df86871e2b255"
        run("node","tests/web_smoke.cjs",env={"WAD_PATH":"/tmp/labs-miniwad.wad"})
        run("python3","tools/shareware.py","--distribution","build/web")
        for name in ROOT_FILES: copy(Path("build/web")/name,dest/name)
    elif app=="riddim":
        for script in ("tests/riddim_test.cjs","tests/riddim_pcm_test.cjs","tests/riddim_unlock_test.cjs","tests/riddim_device_test.cjs"):
            node(script)
        run("sh","build.sh","riddim-fast")
        run("sh","build.sh","riddim-web")
        node("tests/riddim_browser_test.cjs",True)
        node("tests/riddim_native_web_test.cjs")
        copy("build/riddim/web",dest/"riddim-native")
        copy("web/riddim",dest/"riddim-prototype")
        copy("web/riddim-entry",dest/"riddim")
    elif app=="rizzista":
        run("sh","build.sh","rizzista-fast",env={"CXX":"g++"})
        run("sh","build.sh","rizzista-web")
        node("tests/koper/studio_web_test.cjs")
        copy("build/koper/web/studio.html",dest/"rizzista/index.html")
        for source,target in (("index.html","classic.html"),("LICENSE","LICENSE"),("NOTICE.md","NOTICE.md")):
            copy("build/koper/web/"+source,dest/"rizzista"/target)
    elif app in ("hekta","gravitom"):
        run("sh","build.sh",app+"-fast")
        run("sh","build.sh",app+"-native")
        if app=="hekta":run("build/hekta/host-test","160,160")
        run("sh","build.sh",app+"-web")
        for webkit in (False,True): node("tests/"+app+"/browser.cjs",webkit)
        copy("build/"+app+"/web",dest/app)
    elif app in ("casibari","yuana"):
        arcade(app,dest)
    elif app=="hellyard":
        run("sh","build.sh","hellyard-fast")
        run("sh","build.sh","hellyard-web")
        node("tests/hellyard/browser_test.js")
        for webkit in (False,True): node("tests/hellyard/smoke_test.js",webkit)
        copy("build/hellyard/web",dest/app)
    elif app=="wolf":
        run("python3","tools/build_wolf.py")
        for webkit in (False,True): node("tests/wolf/loader.cjs",webkit)
        for file in (ROOT/"build/wolf").rglob("*"):
            assert file.suffix.lower() not in {".wl1",".shr",".exe"} and file.name.lower()!="1wolf14.zip"
        assert not (ROOT/"build/wolf/demo").exists()
        assert not (ROOT/"build/wolf/shareware.json").exists()
        copy("build/wolf",dest/"wolf")
    elif app=="neverball":
        run("python3","tests/neverball/test_build.py")
        run("sh","build.sh","neverball-web")
        run("sh","build.sh","neverball-fenix-web")
        run("c++","-std=c++17","-O2","-Ibuild/neverball-fenix/gl4es-headers/include",
            "-Ibuild/neverball-fenix/generated/graphics/fenix","tools/neverball/fenix/adapter.cpp",
            "tools/neverball/fenix/test.cpp","build/neverball-fenix/generated/graphics/fenix/fenix3d.cpp",
            "-o","build/fenix-fast")
        run("build/fenix-fast")
        node("tests/neverball/browser.cjs")
        for webkit in (False,True):node("tests/neverball/fenix_browser.cjs",webkit)
        copy("build/web/neverball",dest/"neverball")
        copy("build/web/neverball-fenix",dest/"neverball-fenix")
    elif app=="allinone":
        run("python3","tools/build_allinone.py","test")
        for script in ("app.js","fenix.js","cad-files.js","doom_wolf.js","touch-deck.js","hellyard.js"):
            run("node","--check","web/allinone/"+script)
        node("tests/allinone_engines/classic.cjs")
        node("tests/allinone/cad_files.cjs")
        node("tests/allinone/touch_deck.cjs")
        run("python3","tools/build_allinone.py","web")
        run("python3","tools/allinone_engines/build.py","--output","build/allinone/web/engines")
        run("node","tests/allinone_engines/wasm.cjs",env={"BROWSER":"node"})
        node("tests/allinone_engines/wasm.cjs",True)
        # Licensed already-published silent FENIX ports, not a second Core.
        # The maintainer-supplied IWAD is test-only; no game data is shipped here.
        run("python3","tools/allinone_engines/stage_fenix.py")
        run("node","tests/allinone/browser.cjs",env={
            "BROWSER":"webkit",
            "ALLINONE_DOOM_WAD":str(ROOT/"assets/doom-shareware/DOOM1.WAD"),
            "ALLINONE_REQUIRE_GUESTS":"DOOM,NEVERBALL,STK"})
        # The independent Wolf engine build and local ZIP flow are covered;
        # actual Wolf play requires the owner's archive on their device.
        for path in (ROOT/"build/allinone/web").rglob("*"):
            assert path.suffix.lower() not in {".wad",".wl1",".shr",".data",".exe",".ogg",".mp3"}
            assert path.name.lower()!="1wolf14.zip"
        copy("build/allinone/web",dest/"allinone")
    elif app=="stk-probe":
        run("sh","tools/supertuxkart/driver-fast.sh")
        run("sh","tools/supertuxkart/driver-fast.sh","wasm")
        node("tests/supertuxkart/driver_browser.cjs")
        copy("build/supertuxkart-driver/probe-web",dest/"supertuxkart-fenix-probe")
        for name in ("CFenixDriver.cpp","CFenixDriver.h"):
            copy("tools/supertuxkart/driver/"+name,dest/"supertuxkart-fenix-probe"/name)
        copy("tests/supertuxkart/driver_fast.cpp",dest/"supertuxkart-fenix-probe/driver_fast.cpp")
    elif app=="stk-race":
        # Cache only identical compiler inputs in the workflow. Existing
        # main STK release pipeline remains the specialist artifact reuse path.
        out=ROOT/"build/supertuxkart-driver"
        binary=out/"game-build/bin"
        if not (binary/"supertuxkart.wasm").is_file() or not (binary/"supertuxkart.js").is_file():
            run("sh","tools/supertuxkart/build-game.sh")
        site=out/"race-web"
        site.mkdir(parents=True,exist_ok=True)
        for name in ("supertuxkart.js","supertuxkart.wasm"):shutil.copy2(binary/name,site/name)
        run("sh","tools/supertuxkart/race-candidate.sh")
        node("tests/supertuxkart/race_browser.cjs")
        copy("build/supertuxkart-driver/race-web",dest/"supertuxkart-fenix-race")
    else: raise ValueError(app)

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument("app",choices=APPS)
    args=p.parse_args()
    candidate=ROOT/"build/fastlane-candidate"
    if candidate.exists():shutil.rmtree(candidate)
    payload=candidate/"payload"
    payload.mkdir(parents=True)
    build(args.app,payload)
    sha=subprocess.check_output(["git","rev-parse","HEAD"],text=True).strip()
    seal(candidate,args.app,sha)
    print("FAST LANE verified candidate:",args.app,sha)
if __name__=="__main__":
    main()
