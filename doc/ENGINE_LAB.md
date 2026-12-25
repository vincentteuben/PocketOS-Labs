# Engine Lab 001 — Architecture and qualification

## Dependency lock

| Dependency | Pinned revision |
| --- | --- |
| PocketOS | fac3bce1d87224370fe5f2c042545f73f8de8db7 |
| PocketOS Contracts (as selected by PocketOS) | 4fc27a97f209f231f355785defb20fee5df6c1d3 |
| doomgeneric | e257a09527062bfb986b6e5e0780839b6cbd5b71 |

No WADs are included. Users supply their own lawfully accessible game data.
The engine builds from source locally, so no GPL binary is distributed here.
Native file/timer operations in the separate engine process currently use
host POSIX/C runtime, **not** the PocketOS Filesystem or Timer contracts.

## Data flow

```text
PocketOS Core + SILK          isolated local engine process
   native Lab app             pinned upstream engine
   INPUT services  --keys-->  DG_GetKey / monotonic timer
   RGB565 draw     <-frame--  DG_DrawFrame + format conversion
   launch / exit   --life-->  child process / socket
```

- Local Unix sequenced-packet transport. One frame is 320 × 200 × 2 = 128,000
  bytes, native-endian RGB565; alpha is ignored. No cross-host protocol.
- Nonblocking send and receive; a backpressured worker drops new frames.
  Parent consumes at most eight complete packets per Core update.
  Malformed and incomplete packets are ignored. No IPC network socket.
- The display is letterboxed to 4:3 as appropriate for the engine's original
  non-square display pixels; controls and bottom-edge system gesture have
  separate regions. Pixel transport is nearest-neighbor and lossless after
  RGB565 conversion.
- Keyboard snapshots are eight bits, converted to existing engine key
  transitions. Touch buttons supply held state; taps generate a brief pulse.
  The worker is stopped when leaving the app. It has normal host permissions;
  it is not a sandbox for untrusted WADs or third-party executables.
- Optional original music is independent of the engine, obeys normal
  PocketOS playback policy and is stopped on exit. Original game music and
  effects are not delivered and the engine is built without sound modules.
- Temporary engine state is stored in Labs' ignored build tree.

## Qualification

| Gate | Result at initial local implementation |
| --- | --- |
| Upstream source identity | 179 required source/header/license/Makefile blobs verified against Git object IDs |
| Real upstream engine compilation | PASS; linked executable from pinned upstream C sources and original adapter |
| Lab FAST | PASS: conversion, clipping/viewport bounds, touch hit regions, complete frame IPC, invalid path, child teardown |
| Real engine negative test | PASS: malformed local fixture rejected; parent remains running |
| Native app API compilation | PASS against the actual pinned PocketOS RAITH Linux headers |
| Bridge ASan/UBSan | PASS locally with leak detection disabled (runner ptrace prevents LSan); CI runs with normal leak detection |
| Real WAD gameplay | NOT RUN — no authorized game-data file supplied |
| PocketOS RAITH full link/launch | NOT RUN in this environment — no SDL3 SDK / PlatformIO |
| Audio physical playback | NOT RUN; original track generated, decoded and peak checked |
| WASM, Tab5, Cardputer, Windows | NOT IMPLEMENTED — separate non-POSIX transport/lifecycle required |

The CI workflow repeats the FAST, sanitizer, engine build, failure test and
public-header compile gates. It does not substitute these tests for the
actual game/UI acceptance. First operator session: launch, navigate menus,
move, use/fire, HOME, restart; observe memory, frame drops, FPS and audio.

## Next steps

After genuine Linux playability is confirmed with user-supplied data:
measure end-to-end frame pacing; replace the test process transport with
contract-backed storage/timer/input for native targets; implement real
audio effects only from properly supplied data. No expansion into
production main without an explicit design/approval decision.
