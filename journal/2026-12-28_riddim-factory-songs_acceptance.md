# RIDDIM Factory Songs — sprint acceptance

Date: 2026-12-28 · PocketOS Labs · Owner playback acceptance: **5/5 PASS**

## Owner acceptance

Vincent confirmed in the RIDDIM conversation on 28 December 2026:

> Helemaal top team! 😎 Alle 5 de nummers werken!

This records the owner's physical iPad playback acceptance of all five demonstration songs. It does not assert a separately measured physical save/export/import test, device audio level, latency or calibrated audio measurement.

## Release evidence

- Accepted release commit: [4a2b2e0](https://github.com/vincentteuben/PocketOS-Labs/commit/4a2b2e0cffd2ff50d068b4957051e20bf93c2153).
- [FAST and engine CI](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/52190882733): success.
- [Browser WASM CI and Pages deployment](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/52190882781): success.
- [Build and WebKit acceptance job](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/52190882781/job/161390103561): native adapter FAST, RIDDIM native PocketGUI FAST, native WASM build and WebKit audio acceptance all passed.
- [Pages deployment job](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/52190882781/job/161393056200): success.
- [Earlier failed WebKit export test](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/52189808752/job/161386705735): download wait timed out. Native anchor download and stable save-slot elements fixed the regression; final run passed.
- [Live iPad entry point](https://vincentteuben.github.io/PocketOS-Labs/riddim-native/?studio=3).
- [Native documentation](../doc/RIDDIM-NATIVE.md), [factory example FAST](../tests/riddim_v2_examples.cpp), [WebKit integration test](../tests/riddim_native_web_test.cjs).

## Factory songs

All five projects are original and editable in RIDDIM. The supplied acoustic-style timbres are synthesized approximations, not recordings of acoustic instruments. Each project contains nine tracks, five four-bar patterns and a 40-bar arrangement.

| Song | Genre | BPM | Approx. duration | Owner playback |
|---|---|---:|---:|---|
| Palm Shade | Acoustic-style reggae | 84 | 1:54 | PASS |
| Mirrorball Circuit | Funky disco house | 124 | 1:17 | PASS |
| Skyline in Amber | Euphoric hardstyle | 150 | 1:04 | PASS |
| Iron Pulse | RAW hardstyle | 155 | 1:02 | PASS |
| Voltage Rush | RAW Frenchcore | 200 | 0:48 | PASS |

Palm Shade starts loaded but stopped in the Song workspace. The original 132 BPM four-drum groove is retained as a bonus in Pattern. Six independent local save-slots plus individual project export/import are supported; factory songs cannot be overwritten. Legacy V2 compatibility is retained.

## Automated and supplemental test results

Native FAST checks factory projects, distinct arrangements, rendered sections and project round trips. WebKit exercises audio and the browser project workflow. In a separate local native full-arrangement render performed during the sprint, every song reached the end of its arrangement and had zero clipped PCM samples. This supplemental observation is not a continuous CI fixture or a measurement on Vincent's iPad.

Live controls are applied at the next audio block where compatible; structural changes follow safe pattern boundaries. A hard switch is not claimed to be universally click-free. Browser-local save slots depend on browser storage; project export is the portable backup.

## Scope and closeout

- PocketGUI / native C++ synthesis / WASM, with editable synth voices.
- Frozen PocketOS Core pin: `fac3bce1d87224370fe5f2c042545f73f8de8db7`. RC1 is unchanged.
- The closeout adds documentation and crown assets only. It modifies no runtime code.
- Acceptance criteria for this crown: successful final native FAST and WebKit/deployment, followed by explicit owner confirmation of all five songs on iPad.

## Sprint crown

![RIDDIM Factory Songs crown](2026-12-28_riddim-factory-songs_sprint_crown.png)

[Editable vector crown](2026-12-28_riddim-factory-songs_sprint_crown.svg) · [Sprint journal](2026-12-28_riddim-factory-songs_journal.md)

SHA-256:
- `ea7ccc0745572bb35f837f7de41449237555461abcc4316747cab249b9cd8642` — `2026-12-28_riddim-factory-songs_sprint_crown.svg`
- `edb6504d484f270cd0e785b676d5a5f1e03537c23df49edfe5ee755da187dee6` — `2026-12-28_riddim-factory-songs_sprint_crown.png`
