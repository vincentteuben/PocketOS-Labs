# 2026-12-26 — Sprint crown: Does it run DOOM?

![Does it run DOOM? — Eline × SID](2026-12-26_sprint_crown.png)

**Commemorative design: Eline × SID** (fictional PocketOS team personas).
Three stepped red, gold and green pixel-crown modules represent game input,
the real Silk Launcher and native PULSE overlay, and browser audio. The
four-tile screen is symbolic artwork, not a game screenshot. This award marks
Vincent's positive iPad acceptance of the Labs DOOM sprint; it is not a
production PocketOS release or a replacement for the canonical crown.

## Engineering closeout

- The isolated external engine lab evolved into a WASM/browser target built
  against unchanged pinned PocketOS Core
  [fac3bce](https://github.com/vincentteuben/PocketOS/commit/fac3bce1d87224370fe5f2c042545f73f8de8db7).
  All adapter changes live in PocketOS-Labs. No production Core changes.
- Browser audio activation, sound effect/MUS playback adapters, audio route
  and diagnostics, and one-click default IWAD support:
  [06ff084](https://github.com/vincentteuben/PocketOS-Labs/commit/06ff084aa88ecc406c43df41867bd115cde94831).
  The owner's supplied shareware IWAD is in the owner-private mirror only,
  never in the public Labs tree, artifacts or source archive.
- Real original Silk Launcher (DOOM, Hello, Fountain, Theme) and PULSE,
  edge gestures, keyboard and touch, F10 immersive mode and iPad standalone
  web-app manifest. The same DOOM engine instance pauses and resumes
  across app/overlay switches. PULSE volume drives the WebAudio master;
  brightness is virtual display brightness, not hardware control.
- Accepted code:
  [55c3e5baf07c984156076ba186cf60d31a158675](https://github.com/vincentteuben/PocketOS-Labs/commit/55c3e5baf07c984156076ba186cf60d31a158675).

## Acceptance record

| Evidence | Result |
| --- | --- |
| [Labs FAST and engine](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/51853357735) | Success |
| [Labs browser WASM](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/51853357654) | Success, including WebKit and public artifact game-data exclusion |
| Exact pinned Core, native local adapter test | Launcher, PULSE/HOME pause, resume, PULSE volume and virtual brightness PASS |
| Local WASM test using the authorized private IWAD | 55.4 presented FPS, 2 music registrations, 6 effect calls, pause/resume PASS |
| Earlier iPad audio/default IWAD acceptance | Vincent reported working sound and automatic IWAD loading; earlier browser version reported 60 FPS |
| **Physical owner acceptance, 26 Dec** | Vincent reported playing level 3 smoothly and swiping back to the launcher and into the game. Sprint explicitly accepted. |

The earlier 60 FPS observation is not a fresh measurement of the final
Silk build. The local 55.4 FPS is not a physical iPad measurement.
No hardware acceptance is claimed for Tab5, Cardputer, or other targets.
The public Pages deployment is opt-in; the owner-private mirror contains
the accepted browser build. No public game data is shipped.

## Handover

Use the accepted Labs source revision as a reproducible baseline. Keep the
production Core and Contracts frozen. The native launcher uses a small
Labs catalogue; it is not a claim that the full production app catalogue
is ported. RIZZISTA is an independent Labs experiment; do not merge or
change Team Duchi's work as part of this closeout.

## Journal — fictional office vignette

*De iPad ligt op het whiteboard. Vincent swipet vanuit DOOM naar de launcher,
opent PULSE en keert terug naar het level. Geen nieuwe boot. Geen verloren
spelvoortgang.*

Eline: “Now that is a PocketOS moment.”

SID tikt op de groene golfvorm in de nieuwe kroon. “We finally have sound!”
CP grijnst: “The Core is still clean.” Bob legt de groene FAST-stempel
naast het iPad-acceptatierapport. Lotti: “Guard da pixels, even in Hell!”
Frank schrijft **DOES IT RUN DOOM? — HELL YES.** op de Labs-sprintmap.

## Archive

- Artwork: `journal/2026-12-26_sprint_crown.png`, 1200 × 1200.
- Editable original vector: [2026-12-26_sprint_crown.svg](2026-12-26_sprint_crown.svg).
- SHA-256: `6c02cf41a2d02092237626365b19cf52affcda2f64e6f6409abf84c332f225ef`.
- Git blob: `4bd356dc84aa8e8f3b1c1346ff860a92edf00725`.
- Design visually distinct from Smooth as Silk; blob SHA compared against
  the eleven archived PocketOS crown PNGs from 15–24 December.

❤️💛💚 0x1337 — Hey ho, let's go!
