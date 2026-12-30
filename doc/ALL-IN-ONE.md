# ALL IN ONE — ONE OS, ONE STYLE, EVERY DEVICE

                    Native Silk catalogue
                              |
      +-----------------------+------------------------+
      | nine native PocketGUI apps                      |
      | four engine-only RGB565 adapters               |
      +-----------------------+------------------------+
                              |
                 Pinned PocketOS RC1 Core
                              |
                 Shared virtual RAITH device

Core pin: `fac3bce1d87224370fe5f2c042545f73f8de8db7`. No Core or Contracts
source edits. Boot and all native application lifecycle callbacks execute in
one Core instance. The browser handles the device, file picker, fullscreen,
WebAudio and game-engine loading; it does not implement a second launcher.

## Catalogue

| Native application | Demand-loaded engine descriptor |
|---|---|
| HEKTA | DOOM (engine-only Doomgeneric) |
| RIZZISTA | WOLF3D (engine-only Intenseflow) |
| RIDDIM | NEVERBALL (existing CPU/FENIX) |
| GRAVITOM | STK (existing CPU/FENIX single-track port) |
| CASIBARI | |
| YUANA | |
| HELLYARD | |
| DOEKIE (Doekie Test Park — Timo edition) | |
| NINJACHESS (Ninja Chess — Timo edition) | |

Headless experiments (Runtime on Demand, NEITH mesh, FORTRESS and remote administration) retain their independent headless runtime targets; they are not graphical launcher applications.

The native app registry is frozen at boot. Guests are not OS instances;
each can submit a bounded RGB565 frame only while it is active and Silk is
not transitioning or showing PULSE. HOME and PULSE pause guest simulation
and input, and keep the module and last frame available for resume. Heavy
guests use separate WASM heaps to keep the Core's boot small. DOEKIE and NINJACHESS port the original RAITH Arcade C++ with a direct
RGB565 and touch adapter; see [port provenance](../src/apps/raith_arcade/README.md).
Native RIDDIM
uses 1280×720 geometry under the Labs-only target flag. Koper retains its
working document while switched away. HEKTA honors the shared theme.

The original per-app standalone builds remain independently published.
The existing licensed visual-only FENIX game payloads are used from their
stable sibling routes, not duplicated in the ALL IN ONE release. No
additional server, paid runner, or protected Core modifications.

## iPad

After publishing: open `/PocketOS-Labs/allinone/`, tap Boot PocketOS, choose
an actual Silk tile. HOME and PULSE buttons forward to native Silk. In an
external game the top/bottom-edge swipe zones provide the same actions. HELLYARD uses its original native two-thumb controls, shared HID/gamepad and PCM contracts;
its peer invitation and prepared field pictures are supplied by the same browser device.
Add to Home Screen for browser-chrome-free iPad presentation. Audio starts
only after a real user gesture. Classic game data is selected locally; where
available, previously validated IndexedDB WAD/ZIP records can be reused
after revalidation. No game-data URL is used by this target. Files are not
uploaded. The ALL IN ONE native saves are namespaced to the virtual device;
storage denied or full results in a session-only save warning. Neverball and
STK retain their current silent and session-only port limitations.

## FAST / acceptance

```sh
python3 tools/build_allinone.py test
node tests/allinone_engines/classic.cjs
python3 -m unittest discover -s tests/fastlane -v
node tests/fastlane/preview_storage.cjs
# Emscripten 3.1.74 and Playwright WebKit with dependencies
python3 tools/fastlane/build.py allinone
```

Local native FAST checks the thirteen *actual* Silk tiles, one live registry EUID,
single boot counter, actual native app interaction, state retention, shared
theme, PCM, project storage, and rejected stale/oversize guest frames.

The browser gate checks a real native Core boot and actual Canvas pixels;
tests the three authorized/pre-existing game payloads (maintainer-supplied
DOOM IWAD, silent Neverball and STK visual-only ports) without adding game data
to the new artifact. Wolf WASM compiles and its picker/descriptor lifecycle
is exercised; full gameplay remains a physical-device check with the owner's
authorized ZIP. WebKit is not a physical iPad. Do not claim game or hardware
acceptance without its evidence.

## FAST LANE ownership

Only `allinone/` is owned by this target. Changes to genuinely shared native
app sources select their app and ALL IN ONE; standalone web presentation
changes do not force ALL IN ONE to compile. No game data is copied into this
target. The publisher preserves every previous stable app entrypoint.
