#!/usr/bin/env python3
"""Compares the picture of a board in RIZZISTA with that of KiCad, layer by layer.

    kicad_board_test.py [--keep FOLDER] BOARD.kicad_pcb [...]

Needs KiCad 8 or later (KICAD_CLI names the program), rsvg-convert, numpy and Pillow.
Copper, the edge and the courtyards must be the same but for the pixels along a side.
Layers with text are only told, because RIZZISTA has its own letters.
"""
import collections
import concurrent.futures
import glob
import html
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

import numpy
from PIL import Image

ROOT = Path(__file__).resolve().parents[2]
KICAD = os.environ.get("KICAD_CLI", "kicad-cli")
SIDE = 1600  # Pixels of the longest side.
LEAST = 3  # Pixels, the thinnest line; the same number as in board_test.cpp.
Image.MAX_IMAGE_PIXELS = None


def shown_names(text):
    """What KiCad calls each layer in the name of a picture."""
    names = {}
    for name, own in re.findall(r'\(\d+ "?([^" ()]+)"? \w+(?: "([^"]*)")?\)', text[text.index("(layers"):][:6000]):
        usual = re.sub(r"^(Cmts|Dwgs|Eco1|Eco2)\.User$", lambda m: "User." + {"Cmts": "Comments", "Dwgs": "Drawings"}.get(m[1], m[1]), name)
        for short, long in (("SilkS", "Silkscreen"), ("CrtYd", "Courtyard"), ("Adhes", "Adhesive")):
            usual = usual.replace(short, long)
        names[name] = re.sub(r"[./]", "_", own or usual)
    return names


def near(mask):
    """Everything at most one pixel away from the mask."""
    result = mask.copy()
    for axis in (0, 1):
        for step in (-1, 1):
            result |= numpy.roll(result, step, axis)
    return result


def judge(board, keep):
    with tempfile.TemporaryDirectory() as folder:
        folder = Path(keep) / f"{board.parts[-4]}-{board.stem}" if keep else Path(folder)
        shutil.rmtree(folder, ignore_errors=True)
        (folder / "kicad").mkdir(parents=True)
        (folder / "here").mkdir()
        copy = folder / "board.kicad_pcb"
        shutil.copyfile(board, copy)

        run = subprocess.run([ROOT / "build/koper/koper-test", "--board", copy, "0", "0", "1", "8", "8", folder / "here"], capture_output=True, text=True, errors="replace")
        lines = [line.split("\t") for line in run.stdout.splitlines()]
        if lines[0][0] == "problem":
            return "SKIP " + lines[0][1]
        layers = [p.stem for p in (folder / "here").glob("*.pgm")]
        subprocess.run([KICAD, "pcb", "export", "svg", "--mode-multi", "--page-size-mode", "2", "--exclude-drawing-sheet", "--black-and-white",
                        "--drill-shape-opt", "0", "-l", ",".join(layers), "-o", folder / "kicad", copy], capture_output=True)
        # KiCad puts the board at the corner of the picture. Its place comes from the edge.
        edge = subprocess.run([ROOT / "build/koper/koper-test", "--board-box", copy], capture_output=True, text=True).stdout.split()
        x, y = float(edge[0]), float(edge[1])

        names = shown_names(copy.read_text(errors="replace"))
        wrong, told, letters, scale = [], [], [], None
        pictures = {}
        for layer in layers:
            found = list((folder / "kicad").glob("board-" + re.sub(r"[./]", "_", layer) + ".svg")) + list((folder / "kicad").glob("board-" + glob.escape(names.get(layer, layer)) + ".svg"))
            if not found:
                wrong.append(layer + " has no picture of KiCad")
                continue
            head = found[0].read_text(errors="replace")[:2000]
            wide, high = (float(v) for v in re.search(r'viewBox="[-\d.]+ [-\d.]+ ([\d.]+) ([\d.]+)"', head).groups())
            scale = SIDE / max(wide, high)
            w, h = round(wide * scale), round(high * scale)
            # Both sides draw thin lines a bit thicker, or they fall between the pixels.
            drawing, png = folder / "kicad" / (layer + ".svg"), folder / "kicad" / (layer + ".png")
            thick = lambda m: f"stroke-width:{max(float(m[1]), LEAST / scale) if float(m[1]) else 0:.4f}"
            exact = layer.endswith((".Cu", ".CrtYd")) or layer == "Edge.Cuts"
            text = found[0].read_text(errors="replace")
            theirs = collections.Counter(html.unescape(t).strip() for t in re.findall(r'<g class="stroked-text"><desc>([^<]*)</desc>', text))
            ours = collections.Counter(line[2].strip() for line in lines if line[0] == "text" and line[1] == layer)
            if theirs != ours:
                letters.append(f"{layer} {list((theirs - ours).items())[:4]} instead of {list((ours - theirs).items())[:4]}")
            if exact:
                text = re.sub(r'<g class="stroked-text">.*?</g>', "", text, flags=re.S)
            text = re.sub(r"stroke-width:([\d.]+)", thick, text)
            text = re.sub(r'(viewBox="[-\d.]+ [-\d.]+) [\d.]+ [\d.]+"', rf'\1 {w / scale} {h / scale}"', text, count=1)
            drawing.write_text(text)
            subprocess.run(["rsvg-convert", "-w", str(w), "-h", str(h), "-b", "white", "-o", png, drawing], check=True)
            pictures[layer] = numpy.array(Image.open(png).convert("L")) < 128
        if not pictures:
            return "SKIP, this KiCad cannot read it"
        subprocess.run([ROOT / "build/koper/koper-test", "--board", copy, str(x), str(y), str(scale), str(w), str(h), folder / "here"], capture_output=True)

        for layer, theirs in sorted(pictures.items()):
            ours = numpy.array(Image.open(folder / "here" / (layer + ".pgm"))) > 127
            extra, less = ours & ~near(theirs), theirs & ~near(ours)
            share = (extra.sum() + less.sum()) / max(1, theirs.sum())
            if keep:
                Image.fromarray(numpy.dstack([255 - 255 * (theirs & ~ours).astype("uint8") - 90 * (theirs & ours), 255 - 255 * (ours ^ theirs).astype("uint8") - 90 * (theirs & ours), 255 - 255 * (ours & ~theirs).astype("uint8") - 90 * (theirs & ours)]).astype("uint8")).save(folder / (layer + ".png"))
            exact = layer.endswith((".Cu", ".CrtYd")) or layer == "Edge.Cuts"
            words = f"{layer} {share * 100:.3f}% ({extra.sum()} more, {less.sum()} less)"
            if exact and share > 0.0005:
                wrong.append(words)
            elif not exact:
                told.append(words)
        missing = [f"{line[1]} x{line[2]}" for line in lines if line[0] == "missing"]
        result = "FAIL " + "; ".join(wrong) if wrong else f"PASS {len(pictures)} layers"
        return result + ("\n      own letters: " + "; ".join(told) if told else "") + ("\n      other texts: " + "; ".join(letters) if letters else "") + ("\n      not shown: " + ", ".join(missing) if missing else "")


def main():
    arguments = sys.argv[1:]
    keep = None
    if arguments[:1] == ["--keep"]:
        keep, arguments = Path(arguments[1]).resolve(), arguments[2:]
    files, failed = [Path(a).resolve() for a in arguments], 0
    with concurrent.futures.ThreadPoolExecutor(max_workers=4) as pool:
        for file, result in zip(files, pool.map(lambda f: judge(f, keep), files)):
            failed += result.startswith("FAIL")
            print(f"{file.name}: {result}", flush=True)
    print(f"{len(files)} boards, {failed} failed")
    sys.exit(1 if failed else 0)


if __name__ == "__main__":
    main()
