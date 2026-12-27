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
module.shell(core,work,out)
