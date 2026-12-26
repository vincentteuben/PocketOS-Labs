# FIRST CONTACT — acceptance card

**PASS — 26 December 2026, 04:01:10.814 CET.**

[Original successful CI run](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/51887444120) · [Permanent evidence](../doc/benchmarks/2026-12-26-first-contact/) · [General FAST run](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/51887444117).

| Measure | Observed |
|---|---|
| Local EUID | `5E:27:49:23:91:C5:2F:D2` |
| Remote EUID | `37:1A:3C:A5:B3:F8:F6:59` |
| Independent hosted runners | 2, different host boot fingerprints |
| WASM artifact | Identical SHA-256 |
| Local / remote cold boot | 10.439 / 51.077 ms |
| Local / remote Core boot | 4.207 / 5.268 ms |
| Hello / challenge / response | 56 / 195 / 139 bytes |
| Challenge-response RTT | 5,121.570 ms including artifact relay |
| Human intervention | None |
| Result | FIRST_VIRTUAL_CONTACT |

Acceptance: Runtime FAST, remote runner and local verifier all successful in
the original run. The remote EUID was received by the local guest over its
Radio/NEITH stack, challenged and its response verified. Each runner booted its
own guest. EUIDs, nonce, WASM digest and raw stream hashes agree across evidence.

Scope: this is actual inter-runner virtual contact via GitHub Actions artifact
store-and-forward, not RF, direct live networking, a guaranteed globally unique
identity scheme, or strong peer authentication. No user-owned device was involved.
The documented 5.12 seconds measures the challenge-response including the relay,
not just NEITH execution. Frozen Core RC1 and NEITH are unchanged.

The archive-only closeout checks the original artifact, not a new acceptance run.

![FIRST CONTACT sprint crown](2026-12-26_first-contact_sprint_crown.png)
