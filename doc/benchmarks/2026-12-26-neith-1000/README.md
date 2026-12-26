# Frozen acceptance evidence — 1,000 PocketOS WASM guests / NEITH

**2026-12-26 — accepted test revision, not a new test execution.**

This archive preserves the actual GitHub runner evidence independent of the
temporary Actions artifact. The archived results are a measured baseline for
future comparisons, not a promise of lossless delivery or identical timings.

## Provenance

| Item | Exact value |
| --- | --- |
| Tested Labs commit | [0a4a60b05734ae3a1fba422ff3b3a076063966fe](https://github.com/vincentteuben/PocketOS-Labs/commit/0a4a60b05734ae3a1fba422ff3b3a076063966fe) |
| Frozen PocketOS Core | [fac3bce1d87224370fe5f2c042545f73f8de8db7](https://github.com/vincentteuben/PocketOS/commit/fac3bce1d87224370fe5f2c042545f73f8de8db7) |
| Pinned NEITH RC4 | [96804988a99f1d42095b894b96d19485ffdf7cf1](https://github.com/vincentteuben/NEITH/commit/96804988a99f1d42095b894b96d19485ffdf7cf1) |
| Benchmark source | [tests/mesh_scale.cjs at tested revision](https://github.com/vincentteuben/PocketOS-Labs/blob/0a4a60b05734ae3a1fba422ff3b3a076063966fe/tests/mesh_scale.cjs) |
| Workflow | [NEITH 1000-node stress](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/51885325370) |
| Execution job | [160414055495](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/51885325370/job/160414055495) |
| Original artifact | [17887995475](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/51885325370/artifacts/17887995475) |
| Original artifact archive digest (GitHub-reported) | `sha256:76df5e5cc549c0f223ce995de878abb64c60941f52b01ccb6e80d6e5db0d5697` |
| Original artifact expiry (GitHub-reported) | 2027-03-26T02:40:19Z |
| Runner/compiler | Standard public Ubuntu 24.04; standalone Clang/LLD 18; freestanding WASM |
| Persistent evidence | [Original job-log JSONL records](github-run-51885325370.jsonl) — [SHA256SUMS](SHA256SUMS) |

The JSONL file consists of the exact 28 JSON records emitted to the job log
(9 boot, 10 phase, 9 complete), extracted without their GitHub log timestamp
prefixes. It is not a copy of the binary artifact ZIP and does not have the
same digest. Each case booted 1,000 separate concurrently resident guests.
Nine cases means 9,000 guest boots across the run; it does not mean 9,000
simultaneously resident guests. EUID and memory uniqueness were checked
within each 1,000-node network.

## Bob's acceptance measurements

All figures below are from the GitHub job above, not the earlier local run.
Traffic wall time excludes boot and initial discovery. The 25×40 grid has
1,935 undirected virtual radio links; the fan-in star has 999. Radio RX
capacity is 4,096 bytes per node; expected broadcasts count only receivers
within the 16-hop shortest-path budget. Neither virtual ticks nor the
measured throughput are a physical RF model.

| Profile / case | Offered | Expected deliveries | Verified deliveries | Delivery | Wall time |
| --- | ---: | ---: | ---: | ---: | ---: |
| 8 — 1,000-origin neighbour bursts | 10,000 | 10,000 | 10,000 | 100% | 1,031.42 ms |
| 8 — single-source broadcast | 100 | 51,200 | 48,600 | 94.92% | 23,000.96 ms |
| 8 — 6–14 hop unicast | 200 | 200 | 200 | 100% | 33,711.76 ms |
| 8 — maximum-size FIFO overload | 20,000 | 20,000 | 3,423 | 17.11% | 898.24 ms |
| 8 — same-guest recovery | 1,000 | 1,000 | 1,000 | 100% | 73.54 ms |
| 8 — simultaneous broadcast storm | 1,000 | 361,760 | 8,000 | 2.21% | 386.57 ms |
| 8 — 999-source fan-in | 2,997 | 2,997 | 24 | 0.80% | 4,327.53 ms |
| 128 — 999-source fan-in | 2,997 | 2,997 | 384 | 12.81% | 8,973.96 ms |
| 1,024 — 999-source fan-in | 2,997 | 2,997 | 2,997 | 100% | 21,711.97 ms |
| 1,024 — simultaneous broadcast storm | 1,000 | 361,760 | 170,898 | 47.24% | 4,535.82 ms |
| **Totals across distinct phases** | **42,291** | **814,911** | **245,526** | — | — |

**569,385 expected deliveries were missing.** The overload and storm tests
are intentionally lossy, and a broadcast offer can generate many application
deliveries. No aggregate delivery fraction is used as a single network
reliability score across these unlike workloads.

- **0 duplicate and 0 invalid application deliveries**; all ten phases
  finished with empty queues, no drain-limit hits and a bounded FIFO.
- **2,000 registry checks per network**; all 1,000 EUIDs, guest memories and
  headless Core status matched.
- All nine 1,000-node boot batches: **427.33–449.58 ms** (burst: **436.76 ms**);
  median per-node burst boot 0.342 ms. This uses preloaded WASM bytes and
  excludes GitHub provisioning and the separately measured verification.
- Guest linear memory: **655,360,000 bytes (625 MiB)** for 1,000 nodes, both
  at boot and at the end of every case. Highest host peak RSS:
  **505,741,312 bytes (482.31 MiB)** in the 1,024-source storm. RSS and
  allocated guest linear memory are different measures.
- WASM sizes: default 425,549 bytes; experimental 128 sources 426,636 bytes;
  experimental 1,024 sources 425,704 bytes.
- Direct burst: 9,695 verified deliveries/s. Highest measured aggregate
  application delivery rate, 1,024-source storm: **37,677 deliveries/s**;
  payload goodput 2,411,356 bytes/s. These are not physical radio metrics.
- Across cases: 30,699,606 accepted radio TX bytes; 116,398,546 radio RX
  bytes; 73,369 radio TX-byte refusals. Byte-level counters are not packet
  counts or delivery acknowledgements.

## Frank's findings and boundaries

1. **Source-window scaling:** 24/384/2,997 fan-in deliveries for 8/128/1,024
   source windows respectively, out of 2,997 expected. All 2,997 local
   sends were accepted in each fan-in case; application-phase radio TX
   refusal was zero. This confirms the small source-table bottleneck under
   distinct-source pressure. Discovery is counted separately and the
   lifetime queue peak includes initial discovery.
2. **Backpressure and recovery:** FIFO overload reached the 4,096-byte
   bound. 3,409 local send calls accepted, 3,423 application packets
   received; return status is local byte acceptance, not end-to-end ACK.
   The next wave delivered 1,000/1,000 on the same live guests, without
   reboot or TX refusal. No duplicate/invalid delivery was observed.
3. **Additional delivery limits:** 2,600 missing single-source broadcast
   deliveries occurred without radio TX refusal. A shortest path inside
   the hop budget does not guarantee delivery under the pinned best-effort
   flooding algorithm; the exact missing-route causes were not traced.
   Expanding to 1,024 source windows improved the storm to 170,898/361,760
   deliveries (21.36× the small profile), but incurred 55,888 radio-byte
   refusals. More source slots alone do not provide reliable broadcast.
4. Neither experimental profile replaces the default small runtime.
   No physical RF, persistent reliability, authenticated managed NEITH,
   or public larger request support has been qualified. RC1, Contracts
   and upstream NEITH remain separate. The public request cap is eight nodes.

## Acceptance and future comparison

| Check | Result on tested revision |
| --- | --- |
| [NEITH 1000-node stress](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/51885325370) | Success |
| [Runtime on Demand FAST](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/51885325468) | Success |
| [Labs FAST and engine](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/51885325461) | Success |
| [Labs browser WASM](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/51885325378) | Success |

The original GitHub job passed identity, memory isolation, payload integrity,
bounded queues and drainage. Loss under stress is a measured outcome, not
an all-packets-green claim. An earlier local FAST run hit the existing PVM
time budget; the local repeat and GitHub FAST passed without relaxing it.

The record is frozen. Compare future authorized tests against the same
source revision, topology, profiles, payload sizes and offer/drain schedule.
Do not turn variable wall-time measurements into hard guarantees; preserve
offer/accept/delivery and corruption/duplicate counters separately. The
historical report does not silently promote MESH1024 to production or an
automatically scheduled workload.

### Zero-runner offline verification

From this directory:

```sh
sha256sum -c SHA256SUMS
python3 verify.py
```

This checks the archived digest, the nine complete scenarios against
their boot/phase records, the pins, measured counts and queue/integrity
invariants. It neither instantiates WASM nor launches GitHub Actions.
The verifier checks **historical** values, not future performance gates.
No new scale run is needed to read or verify this evidence. Further large
stress runs require Vincent's explicit approval; no paid runners or
permanent services are part of this archive.
