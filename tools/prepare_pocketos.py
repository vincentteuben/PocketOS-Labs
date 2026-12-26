#!/usr/bin/env python3
"""Place the Lab app into a disposable PocketOS checkout; never touch its origin."""
from pathlib import Path
import argparse
import shutil
import subprocess

ROOT = Path(__file__).resolve().parents[1]
PIN = "fac3bce1d87224370fe5f2c042545f73f8de8db7"


def run(*args):
    subprocess.run(args, check=True)


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("source")
    args = parser.parse_args()
    target = ROOT / "build" / "pocketos"
    app = target / "src" / "apps" / "hello_world"
    marker = target / ".pocketos-labs-overlay"

    # Refuse to overwrite any pre-existing, unrecognized directory.
    if target.exists() and not marker.is_file():
        raise SystemExit(f"Refusing to overwrite {target}; move it out of Labs first.")
    if not target.exists():
        target.parent.mkdir(parents=True, exist_ok=True)
        run("git", "clone", "--no-hardlinks", "--no-checkout", args.source, str(target))
        run("git", "-C", str(target), "checkout", "--detach", PIN)
        marker.write_text(PIN + "\n")

    head = subprocess.check_output(["git", "-C", str(target), "rev-parse", "HEAD"], text=True).strip()
    if head != PIN or marker.read_text().strip() != PIN:
        raise SystemExit("Unexpected PocketOS baseline. Move the old Labs checkout first.")

    # Disable all network-write routes from this disposable copy. Dependency
    # scripts may still fetch their pinned upstream sources normally.
    run("git", "-C", str(target), "remote", "set-url", "--push", "origin", "disabled://PocketOS-Labs")
    run("git", "-C", str(target), "submodule", "update", "--init", "--recursive")
    for src, name in [
        ("doomlab.cpp", "hello_world.cpp"), ("bridge.h", "bridge.h"),
        ("bridge.cpp", "bridge.cpp"), ("design.svg", "design.svg")
    ]:
        shutil.copyfile(ROOT / "src/apps/doomlab" / src, app / name)

    sources = target / "src" / "sources.sh"
    old = "$ROOT/src/apps/hello_world/hello_world.cpp"
    new = old + " $ROOT/src/apps/hello_world/bridge.cpp"
    text = sources.read_text()
    if new not in text:
        if text.count(old) != 1:
            raise SystemExit("Unexpected PocketOS app source manifest.")
        sources.write_text(text.replace(old, new))

    # Labs' native Linux host boot hook, only in the throw-away checkout.
    # No edits to the canonical Core or original checkout.
    host = target / "src/platform/raith_null"
    for name in ("euid.h", "boot_identity.h", "linux_euid.h"):
        shutil.copyfile(ROOT / "src/runtime" / name, host / name)
    main_cpp = host / "main.cpp"
    text = main_cpp.read_text()
    include = '#include "pocketos/internal.h"'
    patched_include = include + '\n#if defined(POCKETOS_RAITH_LINUX) && defined(__linux__)\n#include "boot_identity.h"\n#include "linux_euid.h"\n#endif'
    old_boot = "    if ( !os->init() ) return -1;"
    new_boot = old_boot + """
#if defined(__linux__)
    if ( !rod::publish_boot_identity( *os, rod::allocate_linux_euid() ) ) return -1;
#endif"""
    if patched_include not in text:
        if text.count(include) != 1 or text.count(old_boot) != 1:
            raise SystemExit("Unexpected pinned Linux boot host")
        text = text.replace(include, patched_include).replace(old_boot, new_boot)
        main_cpp.write_text(text)
    elif new_boot not in text:
        raise SystemExit("Incomplete Labs boot identity overlay")

    print("Labs overlay ready:", target)


if __name__ == "__main__":
    main()
