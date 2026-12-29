# GRAVITOM — final acceptance card

**29 December 2026 · ACCEPTED by Vincent on iPad**

> Speelt geweldig! Ik vind hem helemaal klaar zo! Maak maar een sprintkroon!

Vincent then explicitly requested final closeout and push to Labs main. This is
owner playability acceptance, not a measured FPS claim or evidence of every
possible throw on the physical device.

![GRAVITOM sprint crown](2026-12-29_gravitom_sprint_crown.png)

## Accepted scope

- Original FENIX arcade crash-test dummy and straight titanium staircase in
  the animated ARENA V2 circular deck, with light/dark PocketOS themes.
- Free-touch orbit during OVERVIEW, two-stage AIM (nine selectable points,
  then arrow angle and force), cinematic DISMOUNT and result, and a single
  bottom-right action for retry.
- Actual off-centre ragdoll impulses with 120 Hz physics and momentum retention;
  a measured three-flip example (projected body axis, approximate arcade
  metric) reached nine distinct stairs and 4,656 points. Unique stair scoring
  remains protected from the diagonal/floor exploit (maximum 120 floor points).
- Original SHOWTIME soundtrack, sampled/synthesized Foley, genuine Silk HOME,
  shared services and local high-score persistence.
- [Official ARENA V2 design and gameplay reference](../doc/GRAVITOM.md).

## Evidence

| Gate | Result |
| --- | --- |
| Accepted source | [64ab7ff](https://github.com/vincentteuben/PocketOS-Labs/commit/64ab7ff3a543b129c0c6b23f3597a4dd995e84c9) |
| FAST | 952 general + 243 impact-specific launch cases; 216 camera combinations; nine touch targets; audio, render and score regressions passed |
| Native PocketOS acceptance | Real input flow, selected impulse, stereo audio, theme, HOME/resume and score passed |
| Chromium + WebKit | [Exact candidate run 52428142180, attempt 2](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/52428142180/attempts/2): both passed after initial WebKit canvas timeout |
| Preview publisher | [Run 52429351916](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/52429351916): success; exact SHA verified in the live Pages manifest |
| ALL IN ONE native FAST (closeout) | 296 checks passed; both AIM stages, selected impact and state retention through Silk app switches |
| iPad | Owner's explicit acceptance above; physical SHA and measured FPS not independently captured |

[Accepted iPad preview](https://vincentteuben.github.io/PocketOS-Labs/preview/gravitom-impact-tumble/gravitom/) · [Permanent GRAVITOM link](https://vincentteuben.github.io/PocketOS-Labs/gravitom/) · [Sprint journal](2026-12-29_gravitom_journal.md) · [Crown SVG](2026-12-29_gravitom_sprint_crown.svg).

Core remains pinned to RC1 `fac3bce1d87224370fe5f2c042545f73f8de8db7`.
The crown is original vector artwork. Labs main integration uses the existing
FAST LANE gates; permanent route publication depends on the new main candidate
completing those gates. The acceptance preview is preserved.

**ONE OS — ONE STYLE — EVERY DEVICE**
