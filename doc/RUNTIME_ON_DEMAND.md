# PocketOS Runtime on Demand — Experiment 004

## Architecture

```
ChatGPT GitHub connector / owner issue / manual workflow dispatch
    -> GitHub-hosted job (fresh isolated request; no standing service)
    -> validated version-1 or version-2 JSON, typed numeric dispatch
    -> native WebAssembly (wasm32-unknown, Clang + LLD, -ffreestanding -nostdlib)
    -> real frozen PocketOS Core / Registry / PVM1 per node + exact Contract ABI
    -> optional isolated NEITH mesh through virtual Radio byte queues
    -> structured JSON result + CI artifact -> original GitHub issue
```

Baseline: `vincentteuben/PocketOS@fac3bce1d87224370fe5f2c042545f73f8de8db7`
(RC1 freeze). The canonical Core source manifest, `atum/web/runtime.cpp` and
`atum/interactive/allocator.cpp` are linked as-is. The Labs build reads a clean
pinned checkout and never patches or pushes it. No vendor code is committed.
The wasm module has only five imports (`rod_host.monotonic_us`, `utc_seconds`,
`utc_date`, `radio_tx`, `radio_rx`). No Emscripten, WASI, filesystem, HTTP, shell, display or Node APIs
are linked into it. Node's built-in WebAssembly engine is the *host* only.
The module has bounded linear memory (maximum 2 MiB), fixed 256 KiB stack,
512-byte VM RAM, 768-byte PVM1 packages, 256-instruction/4 ms lifecycle budget,
16 RAM files of 4096 bytes each and dedicated 512-byte guest Console queues.
Clock is read-only UTC. Host RAM telemetry is deliberately not exposed.

## Build and test

Install standalone Clang/LLD (CI uses Clang 18), Git, Python 3, Node 20+ and a
native C++17 compiler for the existing Labs bridge test. Run `sh build.sh runtime`
then `sh build.sh fast`. `CLANGXX` selects the standalone clang++ binary;
`sh build.sh runtime --core /path/to/clean/frozen/core` uses a local checkout.
The default clones are `vendor/pocketos` and `vendor/neith`. Use
`--neith /path/to/clean/pinned/neith` to select an existing checkout. The build
reuses cached objects and checks both exact dependency SHAs; on CI the WASM artifact is cached against the
adapter/compiler profile. No graphical target or third-party game assets are
built by this Runtime workflow.

FAST always tests request validation and authorization, and runs the actual
WASM acceptance suite whenever the binary exists. Runtime CI builds the binary
before FAST. `sh build.sh runtime-test` explicitly requires the WASM binary.
The suite checks the module's import list, framebuffer count, live Registry,
stateful PVM lifecycle, memory, guest console, RAM file handles, denial,
malformed packages, instruction budget, all 87 addressable Contract IDs,
instance separation, immutable EUID/NEITH registry values, reserved and collision
rejection, 10 distinct boot samples and five fresh Node-process cold starts.

Performance gates: Core init <100 ms, cold module read/compile/instantiate/init
<1000 ms, simple batch <1000 ms, fresh Node-process end-to-end cold launch
<1000 ms. GitHub scheduling, provisioning, compilation/cache download, artifact
and report latency are separate, not a 1-second remote guarantee. The result
reports `core_boot_ms`, `cold_boot_ms`, `wall_ms`, and per-op `elapsed_ms`;
metrics are measured, not simulation. CI job has a timeout and the actual
runtime subprocess has a separate 15-second deadline.

## Boot identity (EUID)

Every successful Labs boot receives a fresh nonzero unsigned 64-bit EUID. The
trusted Node host uses OS-backed cryptographic randomness (8 bytes), rejects
zero, broadcast `FF:FF:FF:FF:FF:FF:FF:FF` and all already issued values in
the current host process, and fails closed on entropy or retry failure. The
C++ guest initializes the real NEITH node with this exact value before it
becomes ready; no subsequent command can set or reset the identity.

The frozen registry stores `/IDENTITY/euid` and `/NEITH/address` as read-only
STRING values (e.g. `13:37:F7:4A:49:AF:75:4D`). This preserves every bit
without a signed 32-bit registry integer or a lossy JSON Number. The legacy
`/IDENTITY/address` and owner metadata are unchanged; they are not the boot EUID.
The host supplies the exact 64-bit integer to the private boot ABI using
WebAssembly i64 / JavaScript BigInt; no new imports or Contract/PVM IDs.
PVM service policy allows only reads of the two new keys.

A v1 result includes an `euid` field. A v2 result includes an `euid` for every
node; packet addresses include the full real EUID. Node labels are only
request-local conveniences, never network addresses. The EUID is stable
through a boot and regenerated on each new boot, including fresh processes.
64-bit randomness gives probabilistic worldwide uniqueness, not a mathematical
guarantee across independent hosts. There is no global allocator or persistent
device identifier and EUID is not a credential.

The Labs graphical browser boot obtains its EUID with Web Crypto, and the
native Linux RAITH Labs overlay uses `getrandom`; both publish
`/IDENTITY/euid` in the same actual registry. They do not yet have a NEITH
transport, so only headless Runtime publishes `/NEITH/address`. RC1 and the
readonly pinned Core and NEITH source repositories remain unmodified. Linux
overlay changes are limited to the disposable Labs checkout.

## Request protocol (v1)

Send a plain JSON object with `version: 1` and `commands`: a list of 1–32
operations. Max request size 32 KiB. No unknown fields. Hex is a contiguous
hexadecimal string without spaces. The entire batch is one ephemeral OS boot;
all commands share the same VM/registry/RAM state. Never assume persistence
between jobs. A failed runtime command stops the batch; a recoverable negative
ABI status is explicitly returned and is not an interpreter fault.

| op | Parameters |
| --- | --- |
| `version`, `core_status`, `vm_status` | none |
| `registry_list` | optional `prefix` (defaults `/`) |
| `registry_get` | `path` |
| `vm_call` | `id` (1..87), optional `hex` (up to 128 bytes) |
| `vm_load` | `hex` (validated PVM1 package, up to 768 bytes) |
| `vm_start`, `vm_tick`, `vm_stop` | none |
| `vm_event` | `type` (0..19), `x`, `y`, optional `dx`, `dy`, `duration_ms` |
| `vm_memory` | `offset`, `count` (within 512 bytes and actual VM allocation) |
| `vm_input` | `hex` (up to 512 bytes) |
| `vm_output` | none; drain guest output |

See `examples/runtime/smoke.json` for a ready request. To make a stateful guest,
use the frozen Core `tools/pvm_asm.py` to compile the supplied assembly example
and convert the package with `python3 -c 'from pathlib import Path; print(Path("/tmp/app.pvm").read_bytes().hex())'`.
Include the byte string in `vm_load`, then `vm_start`, `vm_tick`, `vm_event`,
`vm_memory`, `vm_output` and `vm_stop` in the same JSON batch. No shell is exposed.

The real one-shot `vm_call` assembles an ordinary PVM1 program with the given
Contract operation and executes through PocketOSVmInstance. `abi_status` is the
actual signed ABI result; `hex` contains exact little-endian wire bytes from
VM memory, not synthetic values. Other operations return output text/VM state
and data where applicable. File operations have their own result byte in the
successful ABI payload; consult the frozen `doc/VM_CONTRACT_OPERATIONS.md`.

## Request protocol (v2) — isolated virtual radio mesh

Each request starts **1–8 full independent WASM guests in the same execution
job**, with separate linear memory, VM, registry, RAM filesystem, clock state
and NEITH state. The pinned **NEITH RC4** source
(`vincentteuben/NEITH@96804988a99f1d42095b894b96d19485ffdf7cf1`) is
compiled as-is into the module; the host does not implement network routing.
The adapter implements NEITH's existing `radio.h` contract exactly, with
one-byte `radio_tx(uint8_t)` and `radio_rx(uint8_t&)` operations. Empty RX
leaves the caller's byte unchanged. No new PocketOS Contracts or PVM opcodes
are introduced.

```text
 PocketOS 1          PocketOS 2          PocketOS 3       PocketOS 4
 PVM1 / NEITH        PVM1 / NEITH        PVM1 / NEITH     PVM1 / NEITH
      radio <-------------> radio <-------------> radio        radio
          (bounded host byte queues)                         isolated
```

`nodes` is a list of unique positive 32-bit **request labels**. At boot
each guest gets a fresh 64-bit EUID. The host resolves `to` labels to the
destination's own EUID and passes two lossless 32-bit words to the native
NEITH API; no routing or packet source address is manufactured by the host. `links` is a list of unique undirected pairs of known nodes; omit
it for a complete mesh, or use `[]` for no links. Each byte is accepted by
every directly linked receiver or none of them, using a fixed 4096-byte RX
ring per guest; no loopback. A full ring or isolated transmitter returns false.
The host sees bytes only: NEITH itself performs framing, CRC, unicast,
broadcast, duplicate suppression and forwarding. A failed byte may truncate
a frame; its CRC/decoder handles rejection. No delivery acknowledgement or
automatic retry is implied by TX acceptance.

The `commands` list contains 1–64 operations. Every v1 op works in v2 with
an explicit `node` field. Additional operations:

| op | Parameters | Behavior |
| --- | --- | --- |
| `mesh_tick` | optional `rounds` (1–16), `step_ms` (1–1000) | Advance all NEITH nodes in declared order; max 256 rounds per batch |
| `neith_unicast` | `node`, `to`, `hex` (0–224 bytes) | Local acceptance of application bytes |
| `neith_broadcast` | `node`, `hex` (0–224 bytes) | Local acceptance of broadcast |
| `neith_receive` | `node` | Pop one actual application packet or return `packet: null` |
| `neith_send_vm_output` | `node`, `to` | Send 1–224 pending Console output bytes via native NEITH; preserve output on local failure |
| `neith_receive_vm_input` | `node` | Pop packet and feed the existing PVM Console input, reporting source/destination/payload; require room for a maximum-sized packet before pop |
| `radio_stats` | none | Snapshot per-node accepted/rejected TX bytes, consumed RX bytes, peak/current queue |

Clock for NEITH is deterministic, monotonic virtual milliseconds starting at
zero, and separate from the real PocketOS clock; call `mesh_tick` to progress.
The native Console bridge is explicit and bounded, not implicit packet execution.
Use the normal Contract 24 (Console.write) in a real PVM to produce bytes and
Contract 23 (Console.read) to consume received bytes. Sending or receiving a
radio message never triggers VM code execution on its own. Packet objects
contain `source`, `destination` (request labels or "broadcast"), the actual
`source_euid`, `destination_euid` (canonical colon-separated 64-bit hex), and
exact payload `hex`; an empty payload is not an empty inbox. NEITH has one application inbox
slot per guest in the pinned small profile: receive before expecting more
deliveries.

Try the checked-in [four-node example](../examples/runtime/mesh.json):

```sh
sh build.sh runtime
sh build.sh fast
node tools/runtime_job.cjs --request examples/runtime/mesh.json build/runtime/mesh-result.json
cat build/runtime/mesh-result.json
```

The example sends PVM Console output from 1 through relay 2 to 3, reads
"CLICK" from the actual receiving PVM ABI, then broadcasts from 3. Node 4
remains disconnected. Remote use: put the example JSON verbatim into an
authorized `[PocketOS Run]` issue. It uses the same GitHub job and report
as v1. The result includes each guest's EUID, actual cold/core boot times,
total mesh startup and batch wall time, topology, pin, radio counters and
command results. FAST verifies unicast across the missing direct link,
broadcast, duplicate suppression, isolation, PVM console and RAM file
isolation, a seven-link chain of eight guests, max/empty/escaped payloads,
twenty successive forwarded application messages, saturation and strict
schema/authorization. Eight-node boot is gated at <1000 ms.

**Scope:** This uses the isolated experimental legacy NEITH profile. RC4's
managed profile requires trusted HMAC and durable anti-rollback storage,
which this ephemeral lab does not provision. This is intentionally not an RF,
internet-connected, authenticated or persistent mesh; no latency, collision,
interference or RF-loss model is claimed. No public forwarding, OTA, or remote
execution of received messages. It is an isolated deterministic functional
testbed, not a production radio security/delivery qualification.

## Trusted policy and remote transport

- Labs is public. Posts, logs, artifacts and result comments are public. Use
  only non-sensitive test material; do not send credentials, personal data or
  private packages. GitHub issues are an asynchronous command queue, not MCP.
- Only issue creation by authenticated maintainer Vincent (`1383650`), with
  sender matching and `[PocketOS Run]` prefix, triggers a run. Edits/comments
  do not execute. Manual dispatch requires the same actor and main branch.
- Request body is data read from the GitHub event file; never interpolated into
  shell source. Strict structured validation plus a fixed WASM export ABI.
- The execution job has read-only GitHub permissions, no persisted checkout
  credentials and no token passed into the module. A separate reporting job
  alone has `issues: write`, and posts only the capped result to the original
  authorized issue. Complete results are uploaded as artifacts. No auto-close.
- PVM permissions cannot be changed from remote. The native policy grants IDs
  15–17, 21–24, 34–48, 72–74, 80, 83–84; the other IDs remain addressable but
  denied. Read-only UTC clock; RAM-only storage is scoped to VMHOST. Guest
  service access is limited to SYSINFO version/uptime (read), target_fps and
  animations (read/write via the existing typed schema); writes are ephemeral.
  Remote registry get/list are read-only public registry inspection.
- Core's own privilege/shape/bounds validation still applies. No remote
  operator commands, grant changes, arbitrary host paths, reset, shutdown,
  persistent storage, sockets or physical peripherals. This is a lab execution
  boundary, not independent security certification or hardware acceptance.

The public GitHub workflow's result confirms remote routing only after a real
owner-authored smoke request and artifact/comment have been observed. Existing
Labs graphical workflows are separate from Runtime acceptance.

## 100-node NEITH stress (trusted runner only)

The normal remote request boundary stays at eight nodes. The dedicated
[100-node stress workflow](../.github/workflows/mesh-stress.yml) is a trusted,
fixed-input benchmark: each case starts 100 real independent headless WASM
guests in one GitHub execution job, with a 10×10 grid of 180 bidirectional
Radio links. Every boot checks unique 64-bit EUIDs, separate linear memory,
the two actual identity registry keys and headless Core status. No actual RF
or publicly exposed larger request limit is introduced.

```sh
sh build.sh runtime
sh build.sh fast
for scenario in broadcast multihop paced burst saturation many_sources fan_in; do
  node tests/mesh_stress.cjs "$scenario"
done
# Separate, opt-in build: only the NEITH source-window compile-time setting changes.
sh build.sh runtime --neith-profile stress128
PROFILE=experimental-128-sources WASM=build/runtime/experimental128/PocketOS.wasm \
  node tests/mesh_stress.cjs many_sources
PROFILE=experimental-128-sources WASM=build/runtime/experimental128/PocketOS.wasm \
  node tests/mesh_stress.cjs fan_in
```

The test drives the guest's native ABI, not a simulated network layer. It
counts distinct verified (message, destination) deliveries, duplicate and
invalid packets, local TX acceptance/refusal, host queue saturation and
actual elapsed time. Broadcast expectations exclude receivers outside the
16-hop shortest-path budget. It is still best-effort flooding, not a
shortest-path routing guarantee; forwarded traffic can take longer routes.
Saturation intentionally offers 1000 maximum-size packets without any RX
servicing, then drains the queues. Source-window pressure is independently
tested through paced broadcasts from 100 origins and fan-in from 99 origins.
The 128-source profile does not change inbox depth, radio capacity, the
default small binary, upstream NEITH or the frozen PocketOS Core.

JSONL reports include actual per-node boot and total boot measurements,
allocated linear memory and process RSS, unique application deliveries/s and
payload goodput (not RF throughput), virtual time, actual wall time and radio
counters. Each case boots a fresh network; timing and crypto-generated EUIDs
vary. Virtual ticks are deterministic scheduling steps, not physical latency.

## 1,000-node scale and overload benchmark

The dedicated [1000-node workflow](../.github/workflows/mesh-scale.yml)
uses **one GitHub execution job**, six cases using the unmodified default
small profile and three cases using opt-in experimental source profiles.
Each case boots a fresh network of 1,000 actual headless pinned PocketOS
WASM guests; every guest is serviced each virtual tick. No host routing,
mock guest or enlarged public request schema is involved. Both identity
registry values and headless framebuffer status are checked for every node.

- A 25×40 grid (1,935 undirected Radio links): 10,000 unicasts from 1,000
  concurrently offering senders, 100 single-source broadcasts, 200
  6–14 hop multicase unicasts, a 20,000-maximum-size-packet burst without
  RX service, a post-overload 1,000-packet wave using the same guests
  (no reboot), and 1,000 concurrent broadcast sources.
- A 999-leaf star: three packets per distinct leaf, all targeting the
  same hub, batches of 16 frames below FIFO capacity. This separates
  source-window pressure from queue saturation. Compare 8, 128 and
  1,024 sources; discovery is measured separately.
- Repeat the broadcast storm with 1,024 source windows. Both the
  128 and 1,024 variants are **benchmark-only separate binaries**;
  the default small runtime, upstream NEITH, RC1 and 8-node remote
  request boundary are unchanged. Increasing source slots does not
  add guaranteed delivery, RF capacity, authentication, inbox depth,
  retransmission or shortest-path routing.

```sh
sh build.sh runtime
sh build.sh fast
node tests/mesh_scale.cjs burst
node tests/mesh_scale.cjs saturation
node tests/mesh_scale.cjs storm
node tests/mesh_scale.cjs fan_in
sh build.sh runtime --neith-profile stress1024
PROFILE=experimental-1024-sources WASM=build/runtime/experimental1024/PocketOS.wasm \
  node tests/mesh_scale.cjs fan_in
```

All cases produce JSONL boot, phase and complete reports, including verified
EUID/memory/registry counts, process peak RSS and allocated guest memory,
offered and verified deliveries, TX acceptance/refusal, duplicates and invalid
payloads, wall-time delivery rates, per-packet latency, actual radio byte
counts and remaining queue length. Each phase is bounded at 2,048 drain
ticks; the workflow also imposes a per-case wall timeout. Integrity
and empty queues are hard gates; delivery loss is measured and reported,
not classified as a duplicate or integrity failure. Broadcast expected
deliveries include only recipients within the 16-hop *shortest-path* budget;
NEITH's actual flood can reach fewer. Virtual ticks do not represent
physical RF latency or throughput; total boot time excludes loading the
WASM bytes and GitHub provisioning. No RF, public forwarding or external
traffic occurs.

### Frozen 1,000-node acceptance evidence

See [the 26 December 2026 benchmark archive](benchmarks/2026-12-26-neith-1000/README.md)
for the verified GitHub results at tested revision `0a4a60b`, original JSONL
records, SHA-256 and offline verifier. Reading or verifying the archive does
not rerun the benchmark. Further large stress runs require maintainer approval.
