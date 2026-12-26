# Acceptance card — One Thousand (26 December 2026)

**Milestone:** a real, isolated 1,000-guest PocketOS / NEITH laboratory
network, with a reproducible nine-case benchmark. This is a celebratory
Labs milestone, not a production release or physical RF acceptance.

## Jan — verified evidence

- [Frozen benchmark archive](../doc/benchmarks/2026-12-26-neith-1000/README.md)
  and its original 28 JSONL records, SHA-256, offline verifier.
- Tested Labs code: [0a4a60b](https://github.com/vincentteuben/PocketOS-Labs/commit/0a4a60b05734ae3a1fba422ff3b3a076063966fe).
- Preserved archive: [7650ef7](https://github.com/vincentteuben/PocketOS-Labs/commit/7650ef73d75e275b85b9881bd02d7f9350b3d97d).
- Frozen Core: [fac3bce](https://github.com/vincentteuben/PocketOS/commit/fac3bce1d87224370fe5f2c042545f73f8de8db7).
- Real NEITH RC4: [9680498](https://github.com/vincentteuben/NEITH/commit/96804988a99f1d42095b894b96d19485ffdf7cf1).

| Check | Result at tested revision |
| --- | --- |
| [NEITH 1,000-node stress](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/51885325370) | Success |
| [Runtime on Demand FAST](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/51885325468) | Success |
| [Labs FAST and engine](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/51885325461) | Success |
| [Labs browser WASM](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/51885325378) | Success |

The acceptance evidence is from the earlier real GitHub runner, not this
journal commit. The offline archive verification is repeated without
instantiating guests. No new FAST/scale workload is needed for artwork
or prose.

## Bob — memorable measurements

- 1,000 independent WASM guests per case; **436.76 ms** boot for the direct
  burst case (rounded to 437 ms on the crown).
- 1,935 bidirectional virtual Radio links in the 25×40 grid; 999 links in
  the separate star topology.
- 245,526 verified application deliveries; zero duplicates or invalid
  *delivered* packets across ten phases. 569,385 expected deliveries were
  missing across unlike workloads, including deliberate overload.
- 10,000/10,000 neighbour unicasts; 1,000/1,000 recovery packets after
  overloading the same live guests; 0 duplicate/invalid deliveries.
- 8/128/1,024-source fan-in: 24/384/2,997 of 2,997 expected deliveries.
  MESH1024 is an experimental Labs-only build. Its broadcast storm still
  delivered only 170,898/361,760.
- The highest observed aggregate application delivery rate was
  37,677 deliveries/s; not physical RF throughput.

Delivery loss is not concealed by a green integrity test. The full archive
records accepted/refused TX, missing deliveries, wall-time, queue bounds and
all other measurement details. A previous local FAST timing fault cleared
on repeat and GitHub FAST passed without relaxing the limit.

## Eline × SID — crown

SID was selected by random draw from the team roster for this milestone.
The new artwork is a 40×25 lattice warped into the three red, gold and green
crown peaks: exactly **1,000 vertex dots and 1,935 grid links**. The pulse
in the base is a symbolic decorative trace, not measured radio or audio.

- [PNG render](2026-12-26_1000-nodes_sprint_crown.png), 1200×1200.
- [Editable original SVG](2026-12-26_1000-nodes_sprint_crown.svg).
- [Fictional office journal](2026-12-26_1000-nodes_journal.md).

The same date already had a DOOM crown. The milestone-specific filename
preserves both rather than overwriting the first one. RC1, Contracts,
runtime source, default NEITH profile and existing crowns remain untouched.

## Frank — boundaries

No paid runner, larger public remote limit, background workload, actual
radio transmission or permanent hosted service. The ordinary remote
request cap remains eight nodes. Large tests only after Vincent explicitly
approves them. This is an archive-only change; do not rerun stress simply
to read the evidence.

## Archive integrity

PNG SHA-256: `ec46fc75033f48bfb7dc3a95bc3e657bde2f3e76c504336eeab361610646b33c`.
SVG SHA-256: `391501a9c6fb8015af577edcdbca180c4036845cf9e10763161cb2c9f2eb6a72`.
