# PocketOS Runtime on Demand — Experiment 004

## Architecture

```
ChatGPT GitHub connector / owner issue / manual workflow dispatch
    -> GitHub-hosted job (fresh isolated request; no standing service)
    -> validated version-1 JSON, typed numeric dispatch
    -> native WebAssembly (wasm32-unknown, Clang + LLD, -ffreestanding -nostdlib)
    -> real frozen PocketOS Core / Registry / PVM1 instance + exact Contract ABI
    -> structured JSON result + CI artifact -> original GitHub issue
```

Baseline: `vincentteuben/PocketOS@fac3bce1d87224370fe5f2c042545f73f8de8db7`
(RC1 freeze). The canonical Core source manifest, `atum/web/runtime.cpp` and
`atum/interactive/allocator.cpp` are linked as-is. The Labs build reads a clean
pinned checkout and never patches or pushes it. No vendor code is committed.
The wasm module has only three imports (`rod_host.monotonic_us`, `utc_seconds`,
`utc_date`). No Emscripten, WASI, filesystem, HTTP, shell, display or Node APIs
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
The default clone is `vendor/pocketos`. The build reuses cached objects and
checks the exact Core SHA; on CI the WASM artifact is cached against the
adapter/compiler profile. No graphical target or third-party game assets are
built by this Runtime workflow.

FAST always tests request validation and authorization, and runs the actual
WASM acceptance suite whenever the binary exists. Runtime CI builds the binary
before FAST. `sh build.sh runtime-test` explicitly requires the WASM binary.
The suite checks the module's import list, framebuffer count, live Registry,
stateful PVM lifecycle, memory, guest console, RAM file handles, denial,
malformed packages, instruction budget, all 87 addressable Contract IDs,
instance separation, 10 boot samples and five fresh Node-process cold starts.

Performance gates: Core init <100 ms, cold module read/compile/instantiate/init
<1000 ms, simple batch <1000 ms, fresh Node-process end-to-end cold launch
<1000 ms. GitHub scheduling, provisioning, compilation/cache download, artifact
and report latency are separate, not a 1-second remote guarantee. The result
reports `core_boot_ms`, `cold_boot_ms`, `wall_ms`, and per-op `elapsed_ms`;
metrics are measured, not simulation. CI job has a timeout and the actual
runtime subprocess has a separate 15-second deadline.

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
