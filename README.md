# PocketOS Labs

**Experimental software. Protected Core. Unlimited curiosity.**

Independent experiments for Vincent Teuben's [PocketOS](https://github.com/vincentteuben/PocketOS).
Labs has its own main branch. Nothing here is merged, pushed or installed into the
production PocketOS repository, Contracts, ATUM or RAITH.

## Experiment 001 — External engine lab

A Linux native PocketOS app for running an unmodified, separately built
[doomgeneric](https://github.com/ozkl/doomgeneric) engine process. This project
implements original adapter code only. It ships no original game data, levels,
artwork, sound effects or soundtrack. Bring a WAD that you are authorized to
use. No download of game data is automated. The external process uses normal
host privileges: process separation is not a security sandbox.

### Try it

On Linux x86_64, install Git, Python 3, a C/C++17 toolchain, PlatformIO,
CMake, pkg-config, SDL3 development libraries (>= 3.2.2), zlib development
libraries, and optionally FFmpeg (for Lab music).

```sh
git clone https://github.com/vincentteuben/PocketOS-Labs.git
cd PocketOS-Labs
sh build.sh fast
sh build.sh engine
sh build.sh run /absolute/path/to/your-authorized.wad
```

The runner clones the pinned PocketOS source into `build/pocketos`, patches
**only that disposable checkout**, disables its origin push URL, then invokes
the supported PlatformIO `raith_linux` run target. It replaces the existing
Hello app slot rather than increasing Core's app capacity. Open the **DOOMLAB**
tile (or use `app launch DOOMLAB` in the PocketOS console). The engine worker
runs outside Core and transmits complete RGB565 frames over bounded local IPC.

The original PocketOS design, launcher, Home/PULSE gestures, fonts and
navigation remain authoritative. The app uses published PocketOSAppContext
and INPUT services, not Core internals. It does not introduce another
renderer in the OS. Touch controls are the recommended first input path:
hold/tap Up, Down, Left, Right, Fire, Use, OK or Menu. RAITH desktop's physical
left/right keys can switch catalogue apps, so dedicated desktop keyboard
capture remains a follow-up. Escape or bottom-edge upward swipe returns to
HOME. No actual on-device UX acceptance is claimed.

The optional **Iron Circuit** score is original generated instrumental music.
It is not the game's soundtrack. FFmpeg decodes it into a local temporary PCM
clip; PocketOS owns playback, mute and stop. Set `POCKETOS_LAB_MUSIC=off` to
skip it. Engine sound and music are disabled in this first experiment.

### Developer commands

| Command | Purpose |
| --- | --- |
| `sh build.sh fast` | Small, dependency-free native adapter/transport tests |
| `sh build.sh engine` | Fetch the pinned GPL engine source and compile it without game data |
| `sh build.sh test-engine` | FAST plus actual engine rejection of deliberately invalid data |
| `sh build.sh run /path/to/data.wad [local-pocketos-checkout]` | Prepare and run the disposable Linux candidate via PlatformIO |

See [architecture and qualification](doc/ENGINE_LAB.md), the editable
[design sheet](src/apps/doomlab/design.svg) and [third-party notices](NOTICE.md).

## Repository rules

- Never write to the protected PocketOS repository.
- Respect pinned contracts and public interfaces. Record limitations honestly.
- Keep experimental changes here, with design and tests. No generated build
  products, source archives, original game files, or private credentials.
- C++17, readable functions, explicit includes, PocketOS spacing and blank
  lines between independent operations. Third-party source is never reformatted.
- Labs' FAST gate is not PocketOS's production FAST or hardware acceptance.

The original Labs adapter code is MIT, except the engine-linked worker
adapter, which is GPL-2.0-or-later. The externally built engine remains under
its upstream license. See [LICENSE](LICENSE) and [NOTICE](NOTICE.md).

## Experiment 002 — Browser / iPad

The **Labs browser target** links the pinned PocketOS Core and separately
licensed external engine in a WASM module. It uses the RGB565 app compositor
and a virtual display; no change to PocketOS main or the RAITH targets is
necessary. Open the Labs Pages deployment in Safari, select your authorized
DOOM / DOOM II IWAD in Files, and tap **Start met geluid**. The WAD is read
into WebAssembly memory, never uploaded or persisted by the site.

Multitouch, keyboard, measured framebuffer presentation FPS, and WebAudio
are provided by browser adapters. Exact engine sound-effect samples and
the user-supplied MUS score are played from the WAD. Music uses a generic
WebAudio synthesizer with approximate instrument timbres, not an original
OPL emulator; pitch bends and MIDI-only WADs are not yet supported.
The browser pauses rendering when hidden; audio must be activated by touch
on iOS. Start or **Test geluid** resumes WebAudio during the actual trusted
tap, selects the playback audio session where supported, and plays a brief
diagnostic tone. The footer's **Audio: direct/media** switches output paths;
the diagnostic reports measured digital peak and effect/song/voice counters
(not proof of an audible device speaker). An owner-private deployment can
provide a same-origin `default-iwad.json` with a `demo/*.wad` path to
an operator-supplied file; otherwise manual IWAD selection is required.
Public artifacts remain WAD-free. The original 35 Hz game simulation and display FPS are different
metrics. Device acceptance on actual iPad hardware remains separate.

Build with a clean Emscripten 3.1.74 environment:

```sh
python3 tools/build_web.py
node tests/web_audio_test.cjs
python3 -m http.server 8080 --directory build/web
```

All source and licenses for the linked WASM distribution are included as
`source.zip`. The CI artifact and the Pages deployment contain no WAD.

### Experiment 003 — Silk console

The browser builds the original pinned Core launcher and Silk, plus the native
Hello, Fountain and Theme apps. The DOOM tile launches the external engine on
first activation. HOME and PULSE pause simulation and music without recreating
the engine or losing the current level. The host samples the read-only Silk
view (as the native acceptance adapter does); application code uses the public
app context. Core sources are never patched.

- Top-edge swipe down: open PULSE. Bottom-edge swipe up: HOME (actual pinned
  Core defaults). Swipe up in PULSE closes it. F1/Home and F2 are host shortcuts.
- Tap the native DOOM tile or use the launcher arrows and Enter to resume.
- F10 / Fullscreen hides HTML navigation and game controls; the small menu
  offers HOME, PULSE, touch controls and exit. Native fullscreen is attempted
  when supported. On iPad, add to Home Screen as a standalone web app to remove
  Safari browser chrome; the browser cannot force this install.
- The original 640x480 RGB565 framebuffer scales without distortion. PULSE
  volume/mute drives the WebAudio master and brightness controls the virtual
  display only. The physical iPad brightness is not changed.
- GitHub Pages deployment is opt-in via repository variable ENABLE_GITHUB_PAGES
  (set to true after configuring Pages). WASM and WebKit CI run regardless.
  The private mirror may preload the owner-supplied IWAD.

## Experiment 004 — RIZZISTA, draw and change KiCad schematics

A PocketOS app that opens `.kicad_sch` files of KiCad 6 to 10. Drag to move,
use `-`, `+`, two fingers or the wheel to zoom, tap a part for its details and
a sheet to go inside. **Check** walks along untidy places: colliding lines,
lines through a part, parts or texts on top of each other and lines that
leave a pin the wrong way.

**Draw** places parts, leads lines around them, names lines, and moves, turns and
deletes. Lines go along when a part moves. **New drawing** starts from nothing.
Undo and Redo go through every change, and Save gives a file in which only the
changed items differ. Files stay on the device.

```sh
python3 tools/build_koper.py web      # build/koper/web/index.html, one page
python3 tools/build_koper.py linux    # build/koper/koper FOLDER, needs SDL2
python3 tools/build_koper.py test && build/koper/koper-test
```

**Board** makes a printed circuit board of the schematic, where you place parts and draw
tracks, or let **Auto** draw them all.

Start with the [manual](doc/RIZZISTA-MANUAL.md). See
[what works and what does not](doc/RIZZISTA.md), and the
[contract of the core](doc/RIZZISTA-CORE.md) for another user interface on top of it.
