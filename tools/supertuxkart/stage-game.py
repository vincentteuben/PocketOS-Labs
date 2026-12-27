"""Populate the original game's required data tree without any audio assets."""
from pathlib import Path
import shutil
import subprocess
import sys
import assets

source, root = (Path(s).resolve() for s in sys.argv[1:])
root.mkdir(parents=True,exist_ok=True)
extensions = {".png",".jpg",".jpeg",".svg",".xml",".stkgui",".ttf",".otf",".po",
              ".txt",".frag",".vert",".geom",".comp",".glsl",".vsh",".fsh",
              ".tsv",".pem",".as",".tutorial"}
special = {"LICENSE","COPYING","CREDITS","README","supertuxkart.1.5"}
listing = subprocess.check_output(["git","-C",str(source),"ls-tree","-r","--name-only","HEAD","data"],text=True).splitlines()
paths = []
for name in listing:
    p = Path(name)
    if p.parts[0] != "data" or ".." in p.parts:
        raise RuntimeError("Unexpected upstream path")
    # Initial standalone race does not need unrelated challenge definitions,
    # grand prix, replay recordings, or any bundled audio.
    if p.parts[1] in {"music","sfx","replay","challenges","grandprix"}:
        continue
    if p.suffix.lower() not in extensions and p.name not in special:
        continue
    if any(c in name for c in "*?["):
        raise RuntimeError("Unexpected sparse-checkout pattern")
    paths.append(name)
assert "data/stk_config.xml" in paths and "data/supertuxkart.1.5" in paths
# Exact selected paths only; all excluded music/sound/replay stays un-fetched.
subprocess.run(["git","-C",str(source),"sparse-checkout","add","--stdin"],
               input="".join("/"+p+"\n" for p in paths),text=True,check=True)
for name in paths:
    target = root.joinpath(*Path(name).parts[1:])
    target.parent.mkdir(parents=True,exist_ok=True)
    shutil.copyfile(source/name,target)
print(f"Code data: {len(paths)} original visual/configuration files",flush=True)
assets.main(root,source)
for sub in ("challenges","grandprix","replay","music","sfx","gui/icons","gui/screens",
            "gui/dialogs","models","library","tracks","skins","shaders","textures","ttf","po"):
    path = root/sub
    path.mkdir(parents=True,exist_ok=True)
    if not any(path.iterdir()):
        (path/".keep").write_text("")
assert not any(p.name != ".keep" for p in (root/"music").iterdir())
assert all(p.suffix.lower() not in {".ogg",".wav",".mp3",".mid",".flac",".opus",".m4a",".aac",".mod",".xm",".s3m",".it"} for p in root.rglob("*") if p.is_file())
