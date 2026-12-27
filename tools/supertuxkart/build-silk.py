"""Reuse the actual pinned Core/Silk host, with a different app entry."""
import importlib.util
from pathlib import Path
import sys
import shutil

labs, core, work, out = (Path(arg).resolve() for arg in sys.argv[1:])
origin = labs/"tools/neverball/fenix"
sys.path.insert(0,str(origin))
spec = importlib.util.spec_from_file_location("stk_silk_builder", origin/"build.py")
module = importlib.util.module_from_spec(spec)
spec.loader.exec_module(module)
host = work/"silk-host"
host.mkdir(parents=True,exist_ok=True)
out.mkdir(parents=True,exist_ok=True)
launcher = (origin/"launcher.cpp").read_text()
assert 'std::memcpy(game.id,"NEVERBALL",10);' in launcher
launcher = launcher.replace('std::memcpy(game.id,"NEVERBALL",10);','std::memcpy(game.id,"STK",4);')
launcher = launcher.replace("NEVERBALL","STK").replace("Neverball","SuperTuxKart")
(host/"launcher.cpp").write_text(launcher)
# The existing standalone Silk host builds Core with its own Labs-only settings.
# HERE is redirected to this disposable host directory, so copy the same ABI
# settings explicitly instead of falling back to an unrelated platform target.
shutil.copyfile(origin/"pocket_os_settings.h",host/"pocket_os_settings.h")
shutil.copyfile(labs/"tools/supertuxkart/race-shell.js",host/"shell.js")
module.HERE=host
# Emscripten 4 no longer exports HEAP views automatically. The STK page needs
# exactly the RGB565 view; preserve the accepted Neverball build recipe.
original_run = module.base.run

def run_stk(args, *pos, **kwargs):
    if args[0] == "em++" and "--no-entry" in args:
        assert "-sMODULARIZE=1" in args
        args = [*args, "-sEXPORTED_RUNTIME_METHODS=HEAPU16"]
    return original_run(args, *pos, **kwargs)

module.base.run = run_stk
module.shell(core,work,out)
linked = (out/"silk.js").read_text()
if not any(export in linked for export in ('["HEAPU16"]', "['HEAPU16']", ".HEAPU16")):
    raise RuntimeError("Silk WASM is missing its exported RGB565 heap view")
