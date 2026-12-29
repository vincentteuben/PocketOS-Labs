# CASIBARI × Dushi — acceptance card

**29 December 2026 · ACCEPTED by Vincent on iPad (playability / fullscreen)**

> TOP!

Vincent supplied this confirmation with a screenshot of CASIBARI running in Safari on his iPad. The visible game is field **7. Eenrichting**, with the in-game timer at 0:06, 0 of 8 gold collected and the toolbar showing **Exit fullscreen**, HOME and sound enabled. Vincent then explicitly requested the joint sprint crown and this closeout.

The screenshot supports a real-device fullscreen game session; it does not establish that fields 1–6 were completed, that all 60 were physically played, a measured FPS, the physical build hash, HOME/resume or audio function. The user-supplied screenshot is not republished here.

![Joint CASIBARI sprint crown](2026-12-29_casibari-dushi_sprint_crown.png)

## Release and provenance

- Original game by Michel and Team Dushi (Mirla, Gregory, Bernardo, Xiomara).
- [Dushi handover M-0056](https://github.com/vincentteuben/SneakerNet/blob/main/teams/michel/outbox/M-0056.md).
- [Labs PR #9](https://github.com/vincentteuben/PocketOS-Labs/pull/9), verified merged: [8062a11](https://github.com/vincentteuben/PocketOS-Labs/commit/8062a1194216d1833ab532898dde36afdeebfb0a).
- Native C++ game, original procedural art and sound, 60 fields, browser WASM release. No assets from the games that inspired its genre according to the handover.
- [Graphic contract](https://github.com/vincentteuben/PocketOS-Labs/blob/main/src/apps/casibari/design.svg): drawings replayed as game-rule tests; [rule contract](https://github.com/vincentteuben/PocketOS-Labs/blob/dushi/casibari/doc/CASIBARI-CONTRACT.md) from the handover.
- [Play CASIBARI](https://vincentteuben.github.io/PocketOS-Labs/casibari/). Before physical acceptance, the live desktop Chrome session visibly booted PocketOS, displayed the 60-field menu and opened field 1.

## Evidence and limits

| Check | Evidence |
| --- | --- |
| Labs FAST and engine | [Run 52278234272](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/52278234272): success at the PR merge; FAST and native app/public-header checks succeeded |
| CASIBARI rules, drawings, all fields, app in PocketOS | [Run 52353519194](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/52353519194): success |
| Browser build, Chromium, WebKit | In the same historical CASIBARI run: all three steps succeeded |
| Live Pages boot/menu/field 1 | Observed in a desktop Chrome session on 29 December 2026 |
| Physical iPad | Owner confirmation and screenshot of Safari fullscreen with field 7 visible; accepted for playability |
| Physical Android phone / Tab5 | No new evidence |
| Performance / full hardware regression | Not measured or rerun for this closeout |

The historical automation and the owner's actual device test are distinct evidence. The exact deployed WASM SHA was not independently obtained in the device session.

## Closeout

This joint crown and documentation-only closeout do not change app source, Core, Contracts, RC1, build configuration or the published runtime. No new runtime tests were run for the artwork and journal. The iPad acceptance is communicated to Team Dushi separately through SneakerNet; publication alone does not establish that Michel has read it.

[Journal](2026-12-29_casibari-dushi_journal.md) · [Crown (SVG source)](2026-12-29_casibari-dushi_sprint_crown.svg) · [Crown (PNG)](2026-12-29_casibari-dushi_sprint_crown.png)

**ONE OS — ONE STYLE — EVERY DEVICE**
