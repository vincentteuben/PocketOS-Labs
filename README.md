# PocketOS Labs

**Experimental software. Protected Core. Unlimited curiosity.**

Independent experiments for Vincent Teuben's [PocketOS](https://github.com/vincentteuben/PocketOS).
Labs has its own main branch. Nothing here is merged, pushed or installed into the
production PocketOS repository, Contracts, ATUM or RAITH.

## FAST LANE — independent iPad sprints

Work in one `sprint/<name>` branch per experiment. GitHub Actions builds only
the affected apps, then publishes verified previews under
`/PocketOS-Labs/preview/<name>/<app>/` without changing stable iPad URLs.
Use the app-specific FAST target first; merge accepted changes to Labs main.
See [AGENTS.md](AGENTS.md) and [the FAST LANE architecture](doc/FAST-LANE.md).

## Experiment 001 — External engine lab

A Linux native PocketOS app for running an unmodified, separately built
[doomgeneric](https://github.com/ozkl/doomgeneric) engine process. This project
implements original adapter code only. It ships no original game data, levels,
artwork, sound effects or soundtrack in its native engine adapter. Bring a WAD that you are authorized to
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
  products, source archives, or private credentials. No original game files
  except the single pinned, unmodified shareware IWAD and its notice.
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
necessary. Open the Labs Pages deployment in Safari and tap **Start met geluid**.
The original maintainer-supplied DOOM shareware v1.8 IWAD is automatically
selected and preloaded; its pinned SHA-256 is checked before caching in
a single atomic IndexedDB record. On subsequent visits it is read from the local cache.
Choose another authorized DOOM / DOOM II IWAD in Files at any time before
starting, or switch back to shareware. Your own file is read into WebAssembly
memory, never uploaded or persistently cached by the site.

Multitouch, keyboard, measured framebuffer presentation FPS, and WebAudio
are provided by browser adapters. Exact engine sound-effect samples and
the MUS score are played from the selected IWAD. Music uses a generic
two-operator WebAudio FM synth (FM128): 128 original GM-ordered patches,
independent amplitude/modulation envelopes, and 47 synthesized drum voices.
The 48-voice limit counts logical notes, not FM operators. It is inspired by
classic FM cards, not an exact OPL emulator or a proprietary instrument bank.
Pitch bends and MIDI-only WADs are not yet supported. The mobile mix uses
3x music and 1.5x effect bus gain, transparent dynamics control and a soft
peak guard before the PocketOS volume/mute stage.
The browser pauses rendering when hidden; audio must be activated by touch
on iOS. Start or **Test geluid** resumes WebAudio during the actual trusted
tap, selects the playback audio session where supported, and plays a brief
diagnostic tone. The footer's **Audio: direct/media** switches output paths;
the diagnostic reports measured digital peak and effect/song/voice counters
(not proof of an audible device speaker). The Pages build provides a
same-origin `default-iwad.json` with the exact
shareware path, length and SHA-256. A legacy private deployment without a
hash still loads its configured WAD on demand without persistent caching.
Storage denial or eviction falls back to a verified network fetch.
This caches the IWAD, not the entire site for offline play. The original
35 Hz game simulation and display FPS are different
metrics. Device acceptance on actual iPad hardware remains separate.

Build with a clean Emscripten 3.1.74 environment:

```sh
python3 tools/build_web.py
node tests/web_audio_test.cjs
node tests/web_fm_test.cjs  # Playwright WebKit, synthetic notes only
python3 -m http.server 8080 --directory build/web
```

All source and licenses for the linked WASM distribution are included as
`source.zip`, which remains WAD-free. The Pages and browser artifact contain
only the exact unmodified shareware IWAD and its separate notice.
See [shareware notice](assets/doom-shareware/NOTICE.md).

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

## Sprint journal

- [2026-12-30 — TIMO'S ARCADE: Het paard in de achtbaan](journal/2026-12-30_raith-arcade_journal.md) — original Doekie Test Park and Ninja Chess native ports, owner acceptance and shared sprint crown; [verified acceptance card](journal/2026-12-30_raith-arcade_acceptance.md).

- [2026-12-28 — RIDDIM: Five songs, one crown](journal/2026-12-28_riddim-factory-songs_journal.md) — five original factory songs, iPad owner acceptance and sprint crown; [verified acceptance card](journal/2026-12-28_riddim-factory-songs_acceptance.md).

- [2026-12-27 — DOOM: Plug & Play / FM128 BOOST](journal/2026-12-27_doom-plug-play_journal.md) — sprint crown and fictional office journal; [verified acceptance card](journal/2026-12-27_doom-plug-play_acceptance.md).

- [2026-12-26 — FIRST CONTACT II: Het tweede telefoontje](journal/2026-12-26_first-contact-ii_journal.md) — sprint crown and office journal; [verified acceptance card](journal/2026-12-26_first-contact-ii_acceptance.md), [permanent public evidence](doc/benchmarks/2026-12-26-first-contact-ii/).

- [2026-12-26 — FIRST CONTACT: Hallo daar!](journal/2026-12-26_first-contact_journal.md) — sprint crown and office journal; [verified acceptance card](journal/2026-12-26_first-contact_acceptance.md), [permanent original CI evidence](doc/benchmarks/2026-12-26-first-contact/).

- [2026-12-26 — One Thousand: Duizend machines en één koffieapparaat](journal/2026-12-26_1000-nodes_journal.md) —
  the 1,000-node sprint crown and fictional office journal; [verified acceptance card](journal/2026-12-26_1000-nodes_acceptance.md).
- [2026-12-26 — Does it run DOOM?](journal/2026-12-26_sprint_crown.md) —
  owner-accepted iPad DOOM and genuine Silk navigation; sprint crown and
  engineering closeout.

## Experiment 004 — PocketOS Runtime on Demand

A **freestanding wasm32** build of the exact RC1 Core, for ephemeral command
batches rather than a permanent server. No browser, SDL, Emscripten, WASI,
network, host filesystem or always-on hardware. Clang and LLD link PocketOS's
existing freestanding runtime and PVM1 sources without a system C++ library.
The small Node host is only transport, module instantiation, clock input and
bounded virtual radio byte queues; NEITH RC4 runs inside the WASM guests.

```sh
# Linux: standalone clang++ + wasm-ld, Git, Python 3 and Node.js 20+
sh build.sh runtime
sh build.sh fast
node tools/runtime_job.cjs --request examples/runtime/smoke.json build/runtime/result.json
cat build/runtime/result.json
```

Remote: open a Labs GitHub issue titled `[PocketOS Run] <description>` with a
plain version-1 (single guest) or version-2 (mesh) JSON request as its body. Only Vincent's immutable GitHub user
ID can trigger execution. Results are returned to the original issue and as a
workflow artifact. **Labs is public: never use this transport for secrets or
private data.** Manual workflow dispatch on main is also available to Vincent.
No device is required; the job starts a fresh PocketOS instance and discards
its RAM after returning the response. See [Runtime on Demand](doc/RUNTIME_ON_DEMAND.md)
for the complete API, policy and acceptance gates.

### Experiment 005 — Runtime mesh

Boot up to eight independent headless WASM PocketOS nodes inside one GitHub job.
Each boot gets a fresh 64-bit EUID (read-only `/IDENTITY/euid`, and
`/NEITH/address` for the mesh). JSON node labels only refer to the topology;
results include each real EUID and the full source/destination EUID of packets.
The graphical browser and native Linux Labs boots expose the same identity
registry key, without changing RC1.
Each runs real, pinned NEITH RC4 through the unmodified Radio byte contract.
Specify the links between nodes, send native NEITH packets or explicitly bridge
PVM Console input/output, tick the mesh and collect results. No physical RF
or standing infrastructure. RC1, Contracts, NEITH and Radio stay untouched.

```sh
sh build.sh runtime
sh build.sh fast
node tools/runtime_job.cjs --request examples/runtime/mesh.json build/runtime/mesh-result.json
```

See [the v2 protocol](doc/RUNTIME_ON_DEMAND.md#request-protocol-v2--isolated-virtual-radio-mesh)
and [ready-to-run JSON](examples/runtime/mesh.json). This is an isolated
experimental NEITH profile, not a managed authenticated production network.

### Operation FIRST CONTACT — cross-host automatic acceptance

A relevant push to Labs main triggers Runtime FAST and then two independent
hosted runners boot the exact same tested runtime. One broadcasts its boot
EUID over native NEITH, the other replies with a random challenge and verifies
the response. The bounded artifact transport moves only opaque Radio bytes;
the local runner publishes the proof and both measured identities.
[Protocol and evidence](doc/FIRST_CONTACT.md).

### FIRST CONTACT II — external server

A private Cloudflare Worker and an independent Linux runner verified the same
PocketOS WASM over a live WSS connection, with a 29.919 ms challenge-response
RTT and no GitHub artifact relay. [Source](tools/first-contact-ii/) and
[permanent proof](doc/benchmarks/2026-12-26-first-contact-ii/).

## Experiment 006 — PERMANENT CONTACT

Private, bounded on-demand management of a real PocketOS WASM guest: native
info/registry, PVM restart, reboot, allowlisted A/B firmware update and
rollback, native NEITH test. Owner-private WSS; no database, no scheduler.
iPad-local identity, slot and audit persistence; real guest RAM lives only
for a connected session. Frozen Core/Contracts/NEITH remain untouched.
[Admin protocol and build](doc/PERMANENT_CONTACT.md) ·
[Verified external acceptance](doc/benchmarks/2026-12-26-permanent-contact/).

## Experiment 007 — RADIO ADMIN

A headless PocketOS controller sends HMAC-authenticated, replay-protected
management messages as native NEITH unicasts over the private WSS transport.
A separate remote PocketOS mailbox survives managed guest reboot/update/
rollback, preserving management contact while target RAM is replaced.
No browser UI, database, paid runner or Core changes.
[Protocol and CLI](doc/RADIO_ADMIN.md) ·
[Automatic live acceptance](doc/benchmarks/2026-12-26-radio-admin/).

## Experiment 008 — Node TODO

Every headless guest owns a bounded maintenance list, manageable via authenticated NEITH messages in the isolated mesh and existing RADIO ADMIN supervisor. See [Node TODO](doc/TODO.md) and [the runnable request](examples/runtime/todo.json). The RC1 Core and Contract table are unchanged.

## Experiment 009 — POCKETOS FORTRESS

Opt-in private NEITH administration: mutually pinned identities, ephemeral
ECDH, AES-GCM sealed native Radio messages, offline signed A/B firmware
packages, replay rejection across fresh guest sessions, signed receipt chains,
and bounded ingress. No RC1 or Contracts changes, no database, no deployment
or paid service. [Threat model, provisioning and FAST](doc/FORTRESS.md).

## RIZZISTA Studio

Team Dushi's 1.0 RC1 engine is the baseline. Studio adds a PocketGUI presentation
for schematic and PCB work plus a read-only FENIX view of the current board.
The built-in Studio demo is a 555 blinker; classic preserves Dushi's original
demo and layout. User files stay in browser memory and Save downloads them.

- `sh build.sh rizzista-fast`: original engine/host regression suite plus Studio FAST.
- `sh build.sh rizzista-web`: pinned PocketOS Core, real C++ engine and FENIX compiled to WASM.
- Open `build/koper/web/studio.html` offline, or use the Labs Pages
  [RIZZISTA Studio](https://vincentteuben.github.io/PocketOS-Labs/rizzista/) after a successful deployment.
- `classic.html` on Pages (local `index.html`) keeps the classic RC1 interface.
- The 3D preview uses the board outline, tracks, pads, vias and footprint-derived
  procedural component models: banded axial resistors, DIP chips with leads/pin-1
  marks, domed LEDs, electrolytic and disc capacitors, headers and common two-pad
  SMD bodies. Curved bodies use smooth vertex lighting; metallic leads, scored
  capacitor caps, chip markings, a perspective grid and depth-based shadows
  are rendered by the local FENIX preview. Fit uses the projected mesh bounds.
  Unrecognized packages are simplified. Display controls include
  top/bottom/isometric views and separate components, silk, soldermask and copper.
  Studio uses a responsive PocketGUI tool ribbon, desktop rail and inspector;
  compact layouts use touch-sized ribbon and bottom inspector/layers.
  Not a manufacturing/mechanical verification;
  complex outlines, drill cutouts and copper zones may be simplified or omitted.
  No external 3D library/models are downloaded.


## Experiment — RIDDIM Live Synth

[Open the earlier web prototype](https://vincentteuben.github.io/PocketOS-Labs/riddim-prototype/) after Pages deploys. Four-drum demo; shared editable FM128 bank; audio-thread synthesis with live editing. See [RIDDIM Live Synth](doc/RIDDIM-LIVE.md). The native RC1 is not changed.

### RIDDIM Studio — native PocketGUI

[RIDDIM on iPad](https://vincentteuben.github.io/PocketOS-Labs/riddim/) after Pages publishes (native PocketGUI; direct /riddim-native/ also works). The default song is Palm Shade (84 BPM acoustic reggae); the native Project screen includes five original editable factory songs, Vincent’s original 132 BPM groove, and six independent local save slots. One V2 SongStore and ContinuousPlayer power the new synth, bank, sampler, keys, mixer, arrangement and local project workspaces, with live editing and the verified Audio 3 browser transport. Pinned Core, genuine PocketGUI light/dark, 22 editable design screens, native C++ FM128/drum synth and PCM16 contract; old V2 projects open in Labs and the earlier browser prototype remains available. See [RIDDIM Native](doc/RIDDIM-NATIVE.md).

## Registry lifetime experiment

See [volatile/persistent Registry](doc/REGISTRY_LIFETIME.md) for the local, opt-in Runtime-on-Demand snapshot backend and cold-boot examples. Core remains frozen.

## PocketOS Arcade — Team Dushi

- [CASIBARI](https://vincentteuben.github.io/PocketOS-Labs/casibari/): original digging puzzle, 60 fields, [contract](doc/CASIBARI-CONTRACT.md).
- [YUANA](https://vincentteuben.github.io/PocketOS-Labs/yuana/): original platform adventure, 13 levels, [manual](doc/YUANA.md).
- [HELLYARD](https://vincentteuben.github.io/PocketOS-Labs/hellyard/) after Pages publishes: original shooter for two on FENIX, five fields, [manual](doc/HELLYARD.md).

These are separate WASM instances with the real pinned Silk Launcher and native app registration. Use HOME, the launcher tile or Resume, and Fullscreen; if Safari denies fullscreen, add the page to the Home Screen. No Android APK is distributed through this Arcade integration. Original contributions: Team Dushi, PRs #9 and #10, and HELLYARD.

`sh build.sh casibari-fast` / `sh build.sh yuana-fast` run the native contracts. The matching `-web` targets build the browser apps.

## Wolf3D adapter (bring your own authorized archive)

[Open Wolf3D adapter](https://vincentteuben.github.io/PocketOS-Labs/wolf/) after Pages deployment. The existing Team Dushi port requires the unmodified `1wolf14.zip`, selected from the device. It is never downloaded by Labs, shipped, or uploaded. Select the ZIP, start PocketOS, and open WOLF 3D from Silk. The loader and native launcher are tested without game data; actual gameplay requires the original archive. See [the adapter contract](doc/WOLF3D.md).

## HEKTA — parametric CAD

[Open HEKTA](https://vincentteuben.github.io/PocketOS-Labs/hekta/) · [first-sprint guide](doc/HEKTA.md). Native PocketGUI sketch, FENIX extrusion and resolution-adaptive KEHMRA crown material from the original PocketOS SVG. `sh build.sh hekta-fast`, `sh build.sh hekta-native`, `sh build.sh hekta-web`.


## GRAVITOM — original FENIX physics arcade

[Open GRAVITOM](https://vincentteuben.github.io/PocketOS-Labs/gravitom/) after Pages deployment.
One procedural robot and staircase; AIM pans the native FENIX camera behind
the robot, drag changes yaw/pitch, and DISMOUNT returns to overview before
applying the impulse. PocketGUI light/dark, native Silk HOME and resume,
PCM placeholder SFX, and local high score. See [GRAVITOM](doc/GRAVITOM.md).

`sh build.sh gravitom-fast` / `sh build.sh gravitom-native` /
`sh build.sh gravitom-web`.

## ALL IN ONE — integrated single-Core iPad target

[Open ALL IN ONE](https://vincentteuben.github.io/PocketOS-Labs/allinone/) after
verified Pages publication. Thirteen native Silk tiles share one unmodified pinned
RC1 Core and boot identity. Nine Labs apps link directly (including HELLYARD, DOEKIE and NINJACHESS); DOOM/Wolf engine-only
WASM and the existing silent Neverball/STK FENIX engines load on first use
without booting another PocketOS. HOME/PULSE retain the guest session.
Bring your authorized game data if the local verified classic-game cache is
missing. Independent FAST LANE URLs are unchanged.

`python3 tools/build_allinone.py test` runs native integration FAST.
`python3 tools/fastlane/build.py allinone` is the full integration candidate
gate with Emscripten and WebKit. See [ALL IN ONE](doc/ALL-IN-ONE.md).
