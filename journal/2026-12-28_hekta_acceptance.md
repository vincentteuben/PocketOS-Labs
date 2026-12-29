# HEKTA — first parametric CAD sprint acceptance

Date: 2026-12-28 · PocketOS Labs · Owner physical iPad acceptance: **PASS (reported)**

## Owner acceptance

Vincent confirmed in the HEKTA conversation on 28 December 2026:

> Controls voor de Cube zijn flipped (drag left/right up/doen).verder werkt het geweldig!!!!!!

The screenshot demonstrated the rendered crown cube in Material mode with the viewport reporting a 512 px raster. Both orbit axes were corrected in the native application. The owner subsequently confirmed:

> Helemaal top team! 😎 Het werkt op mijn iPad!

This records the owner's confirmation following the orbit correction. The actual build identifier on the physical iPad was not independently inspected. No physical FPS, device timing, separate file round-trip test, or exhaustive CAD acceptance is inferred from this confirmation.

## Release evidence

- First deployed sprint: [7afe73e](https://github.com/vincentteuben/PocketOS-Labs/commit/7afe73e34553dc02ffa82d9a7128334865d99d88).
- First release [native FAST and engine](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/52350210153), [browser WASM build](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/52350210210/job/161915826563) and [Pages deployment](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/52350210210/job/161925522162): success.
- Orbit correction: [5b3c139](https://github.com/vincentteuben/PocketOS-Labs/commit/5b3c1398d0b4efc1356137119f27991121ba0127).
- Corrected release [Labs FAST and engine](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/52367584850): success, including HEKTA's native geometry and adaptive vector texture tests.
- Corrected release [WASM build and browser acceptance job](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/52367584984/job/161975142142): HEKTA native geometry FAST and PocketOS acceptance and HEKTA WASM and browser acceptance passed. Final distribution and deployment status: in progress when this closeout was prepared; see the [browser workflow and deployment](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/52367584984). The published first release is already verified.
- [Live iPad entry point](https://vincentteuben.github.io/PocketOS-Labs/hekta/)
- [Native documentation](../doc/HEKTA.md), [native FAST](../tests/hekta/fast.cpp), [native touch acceptance](../tests/hekta/host_test.cpp), [Chromium/WebKit integration](../tests/hekta/browser.cjs).

## What was built

| Capability | Evidence |
| --- | --- |
| 2D grid, rectangle, dimensions and constraints | Native RASTA, KEHMRA and PocketGUI |
| Parametric regeneration | Native FAST checks a 40 mm cube resized to 60 mm (216,000 mm³) |
| Extrude | Real FENIX 12-triangle mesh; independent or side-linked depth |
| Crown material | Stable semantic face ID and UVs, actual original PocketOS SVG source |
| Adaptive texture | 64, 128, 256, 512, 1024 px RGB565 cache levels; KEHMRA rasterizes vector curves on demand |
| Orbit | Both axes corrected; four directions tested using native Silk touch and browser pointer input, including Material mode |
| Local projects | Versioned .hekta serialization, validation and browser download/import tested automatically |
| Silk | Actual Core boot, Launcher, HOME and resume tested automatically |

The SVG source is byte-identical to the pinned Core design. Generated curve commands retain cubic paths, transforms and colors; no pre-rasterized crown bitmap is compiled into HEKTA. FENIX renders CPU-only RGB565.

## Scope and closeout

- PocketOS Core pin: `fac3bce1d87224370fe5f2c042545f73f8de8db7`. The RC1 Core and Contracts were not changed.
- Sprint 1 supports one rectangular sketch, one extrusion and one attached face material. This is not a general constraint solver or multi-feature CAD system.
- The owner accepted the iPad experience; physical Tab5 acceptance and calibrated performance remain open.
- This closeout adds only the journal, acceptance card and vector/PNG crown assets. Its documentation-only commit uses [skip ci] so it does not restart or cancel the existing runtime release workflow.

## Sprint crown

![HEKTA sprint crown](2026-12-28_hekta_sprint_crown.png)

[Editable vector crown](2026-12-28_hekta_sprint_crown.svg) · [Sprint journal](2026-12-28_hekta_journal.md)

SHA-256:
- `7e8240058aa85844d7d9d474fe359c44cadabeed562e9d9a464c8e70b42ba7b3` — `2026-12-28_hekta_sprint_crown.svg`
- `637e533e42237d89d052c105731846afa24fe5ceea5e3877549b9d6b9562a752` — `2026-12-28_hekta_sprint_crown.png`
