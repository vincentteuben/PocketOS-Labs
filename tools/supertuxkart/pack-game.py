"""Deterministic visual-data pack using the game's already-exported Module.FS.

The standalone Emscripten file_packager requires FS_createPath, addRunDependency
and other exported helpers absent from the pinned game binary. Our shell has
already downloaded game.data before boot, so a synchronous preRun populates
MEMFS using FS.mkdirTree/writeFile. No additional compiler exports are needed.
"""
from pathlib import Path
import json
import shutil
import sys

root, out = (Path(arg).resolve() for arg in sys.argv[1:])
out.mkdir(parents=True, exist_ok=True)
entries = []
size = 0
limit = 160 * 1024 * 1024
for path in sorted(root.rglob("*")):
    if path.is_symlink():
        raise RuntimeError(f"Unexpected symlink in asset data: {path}")
    if not path.is_file():
        continue
    length = path.stat().st_size
    name = "/data/" + path.relative_to(root).as_posix()
    if path.suffix.lower() in {".ogg", ".wav", ".mp3", ".mid", ".flac", ".opus", ".m4a", ".aac", ".mod", ".xm", ".s3m", ".it"}:
        raise RuntimeError(f"Unexpected sound/music asset: {name}")
    if size + length > limit:
        raise RuntimeError("Data pack exceeds 160 MiB")
    entries.append((name, size, length, path))
    size += length
if not entries or not size:
    raise RuntimeError("Empty game data")
with (out / "game.data").open("wb") as target:
    for _, offset, length, path in entries:
        if target.tell() != offset:
            raise RuntimeError("Asset changed during packaging")
        with path.open("rb") as source:
            shutil.copyfileobj(source, target)
        if target.tell() != offset + length:
            raise RuntimeError(f"Asset changed during packaging: {path}")
manifest = json.dumps([e[:3] for e in entries], ensure_ascii=True, separators=(",", ":"))
(out / "assets.js").write_text(f'''// Generated visual-only data package (PocketOS Labs).
(() => {{
    const module = window.Module;
    const entries = {manifest};
    const bytes = {size};
    if (!Array.isArray(module.preRun)) module.preRun = module.preRun ? [module.preRun] : [];
    module.preRun.push(() => {{
        const packageData = module.getPreloadedPackage("game.data", bytes);
        if (!packageData || packageData.byteLength !== bytes) throw Error("Incomplete game data");
        const data = new Uint8Array(packageData);
        const fs = module.FS;
        if (!fs || !fs.mkdirTree || !fs.writeFile) throw Error("STK filesystem API is unavailable");
        for (const [name, offset, length] of entries) {{
            fs.mkdirTree(name.slice(0,name.lastIndexOf("/")));
            fs.writeFile(name, data.subarray(offset,offset+length), {{canOwn:true}});
        }}
        delete module.getPreloadedPackage;
        console.log("STK visual asset data ready", entries.length, bytes);
    }});
}})();
''')
print(f"Packed {len(entries)} visual/config files ({size/1024/1024:.1f} MiB)", flush=True)
