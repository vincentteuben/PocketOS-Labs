# RAITH Arcade ports — Timo edition

Original Vincent Teuben games from
[RAITH Arcade](https://github.com/vincentteuben/arcade/tree/f1b75a01b8fe6eca7ea815970cc07c3ae12173f7/src/games)
at f1b75a01b8fe6eca7ea815970cc07c3ae12173f7. Original game artwork is drawn
by the original C++ functions. The original chess rules/search are preserved.
The source repository is the owner's own Arcade toy-code repository; no external
assets are required.

Two independent PocketOSApp descriptors (DOEKIE and NINJACHESS) are registered
in ALL IN ONE. A small adapter maps the original 800x480 screen into the
existing RGB565 Core, preserving aspect ratio, touch coordinates and font
baselines (using the PocketOS font). Both games are native C++17; their
simulation ticks at 60 Hz capped against large gaps, independent of host render
frequency. Progress is session-only and retained across HOME; PULSE pauses the
simulation. No Core changes, extra renderer, engine process or network calls.

Native acceptance: `python3 tools/build_allinone.py test`. Browser acceptance:
the existing ALL IN ONE WASM build and WebKit gate, including both tiles.
Physical iPad and Android acceptance are separate.
