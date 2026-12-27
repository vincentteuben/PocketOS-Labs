# Acceptance card — DOOM: Plug & Play / FM128 BOOST

**27 December 2026 · PocketOS Labs · Owner accepted**

Owner's acceptance: “Hij speelt geweldig! Sprint klaar!”

Accepted Labs code: [`75e668b`](https://github.com/vincentteuben/PocketOS-Labs/commit/75e668ba085259be41276074574773b05fbaed48).
The archive commit only adds the journal, crown, acceptance card and README journal link; it does not change runtime code or assets.

## Evidence

| Gate | Result | Evidence |
| --- | --- | --- |
| FM128 original synthetic voices | PASS — 128 melodic GM patches and 47 percussion voices (175 rendered in WebKit), bounded 48 logical voices | [Implementation](https://github.com/vincentteuben/PocketOS-Labs/commit/ff6c82a8784fb513ada05716b4bece0a4f46a574) · [FAST engine](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/52120281908) · [WebKit](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/52120281898) · [Runtime](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/52120282004) |
| FM128 BOOST | PASS — music gain ×3, +9.54 dB measured on an isolated synthetic note; SFX gain ×1.5; stress peak 0.8802 full scale; master mute/scaling | [Implementation](https://github.com/vincentteuben/PocketOS-Labs/commit/baf7b4b4ee3b6a44e6c2537578ef63c4c42f7ce3) · [WebKit](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/52122704608) · [FAST](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/52122704629) |
| Default shareware IWAD and cache | PASS — verified preload, one WAD request, cache reload, corruption repair, quota fallback, legacy and offline cache paths | [FAST](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/52141658319) · [WebKit](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/52141658202) |
| Own IWAD / return to default | PASS — WebKit override and revert | [WebKit](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/52141658202) |
| Silk Launcher / PULSE / fullscreen | PASS — navigation, freeze and resume, fullscreen regression | [WebKit](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/52141658202) |
| Distribution | PASS — exact pinned supplied shareware IWAD on Pages; source archive WAD-free | [FAST](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/52141658319) · [Play](https://vincentteuben.github.io/PocketOS-Labs/) |
| RC1 isolation | PASS — frozen Core pin `fac3bce1d87224370fe5f2c042545f73f8de8db7`; no Core/Contracts changes in this sprint | [Accepted commit](https://github.com/vincentteuben/PocketOS-Labs/commit/75e668ba085259be41276074574773b05fbaed48) |
| Owner acceptance | PASS — quoted above, 27 December 2026 | Direct user feedback |

## Regression and repair

The first automated shareware-cache test failed on reload ([original WebKit run](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/52140823145)).
The accepted implementation stores the manifest and ArrayBuffer atomically in IndexedDB. Final FAST and WebKit runs passed; the earlier failure is retained, not erased.

Default IWAD: supplied shareware DOOM1.WAD v1.8, 4,196,020 bytes, SHA-256 `bb449c7480e9a02a62012d041406e8e43daa51caa0650646d1307d8650b8f837`. The WAD is packaged with its separate notice. Custom IWADs are selected locally and not uploaded or persisted.

## Limits

Original electronic FM-style patches, not a byte-accurate OPL/AdLib/Sound Blaster emulator. The measured gain is a digital signal comparison, not a calibrated sound-pressure reading on a phone. Browser cache can be evicted or storage denied; verified download remains the online fallback. Cached WAD availability does not guarantee that the entire site works offline. WebKit CI is not a physical-device performance measurement. The owner confirmed the playing experience; no new physical-device measurements were collected for this closeout.

## Crown integrity (SHA-256)

- [PNG](2026-12-27_doom-plug-play_sprint_crown.png): `ed09f169433156cced6a69917e3f34d2072ec467d3c43aa1b7b9fc21cce40ddd`
- [SVG](2026-12-27_doom-plug-play_sprint_crown.svg): `6cf1f83e13e74942c9dab0130ea1e939cf8181f8f395e0fdd96c3fa2f563912d`
- [Office journal](2026-12-27_doom-plug-play_journal.md)

**CROWN AWARDED · RED / GOLD / GREEN**
