# FENIX × Dushi — acceptance card

**28 December 2026 · ACCEPTED by Vincent on iPad**

> Helemaal top team! 😎 Hij speelt echt geweldig!

This is the owner's physical-device confirmation of playability following the integrated release. It is not a new measured iPad benchmark or separate physical verification of every profile.

![FENIX × Dushi sprint crown](2026-12-28_fenix-dushi_sprint_crown.png)

## Release and scope

- [Team Dushi / Michel, PR #12](https://github.com/vincentteuben/PocketOS-Labs/pull/12), merged into Labs main as [0507f58](https://github.com/vincentteuben/PocketOS-Labs/commit/0507f58f40f853e7aa0c8271ef6966584d491b0d).
- Quality-only baseline: [e2bfb9d](https://github.com/vincentteuben/PocketOS-Labs/commit/e2bfb9d7c8f2b6b4febf895602554ce5ea169545).
- [Play the integrated SuperTuxKart release](https://vincentteuben.github.io/PocketOS-Labs/supertuxkart-fenix-race/?v=0507f58f40f853e7aa0c8271ef6966584d491b0d).
- RGB565, CPU-only FENIX rendering; FAST, QUALITY and QUALITY + AA. Quality shadow, mip, bilinear, foliage and post-AA paths retained. Early outcode rejection, trivial-in clipping bypass, indexed vertex reuse, opaque direct RGB565 copy and a 65,536-color presentation LUT from the integration.
- Genuine Silk HOME and resume validated in browser automation; Neverball and the RC1 core pin (`fac3bce1d87224370fe5f2c042545f73f8de8db7`) unchanged by the integration.

## Test evidence

| Check | Result |
| --- | --- |
| Native FAST (driver, foliage, mip, shadow, AA) | PASS |
| Differential against tuned baseline | 3,000 frames / 1,004,037 rendered triangles; all framebuffer hashes and render counters matched |
| RGB565-to-RGBA conversion LUT | All 65,536 colors matched |
| ASan + UBSan | PASS over 3,000 differential frames; LeakSanitizer not run in this environment |
| Browser FENIX driver | Chromium and WebKit PASS |
| Actual STK race | Chromium and WebKit PASS; touch, CPU-only contexts, three render profiles, Silk HOME / resume |
| Physical iPad | Owner confirms playability; no new FPS measurements supplied |

Previous green CI at the integrated release:

- [Labs Browser WASM](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/52353519317)
- [CASIBARI](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/52353519194)
- [STK FENIX Mesh FAST](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/52353519131)
- [Labs FAST & Engine](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/52353519320)
- [FENIX driver](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/52353519309)
- [Actual STK code-only WASM](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/52353519124)
- [Real race browser smoke and deployment](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/52355405784)

Published race WASM verified against the code-only artifact (SHA-256):
`46062df3905460f0570ab09db8bd6bb8ea5507ef13c10cf2f043200853cea506`.

## Performance context (not iPad FPS)

| Profile | Native CPU ms before → after | STK WASM in Node CPU ms before → after |
| --- | ---: | ---: |
| FAST | 49.2 → 33.2 | 172.4 → 114.7 |
| QUALITY | 78.1 → 68.4 | 255.3 → 247.1 |
| QUALITY + AA | 77.7 → 59.4 | 300.2 → 233.0 |

Native controlled synthetic mesh at 800×600, 29,272 drawn triangles, three runs of 20 measured frames after warm-up; values are medians of run medians. Actual Lighthouse race WASM in Node: two runs per build, 30 measured frames per profile after warm-up, approximately 35,000 triangles; values are mean CPU times. Node does not include real browser presentation costs. QUALITY gain is within run variation. Neither benchmark establishes physical iPad FPS or a sustained 30 FPS with QUALITY + AA. Earlier iPad screenshots taken at different windows/positions are not a controlled comparison.

## Closeout

The sprint is closed on Vincent's physical-device acceptance. The closeout adds only the journal, acceptance card and artwork; no runtime source or release settings changed. No runtime rebuild is needed for this documentation-only closeout.

[Journal](2026-12-28_fenix-dushi_journal.md) · [Crown (SVG source)](2026-12-28_fenix-dushi_sprint_crown.svg) · [Crown (PNG)](2026-12-28_fenix-dushi_sprint_crown.png)

**ONE OS — ONE STYLE — EVERY DEVICE**
