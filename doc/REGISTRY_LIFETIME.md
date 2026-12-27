# Registry lifetime — PocketOS Labs

Two namespaces, one Registry view. The frozen PocketOS Core and Contracts
remain unchanged. This first implementation is in the actual freestanding
Runtime-on-Demand guest and its local Linux/Node host, not the RC1 device UI.

```
/volatile/
    CLOCK/time_ms
    IDENTITY/theme
    CORE/...
    DRIVERS/...
    SERVICES/...
    APPS/...
/persistent/
    IDENTITY/theme
    SYSINFO/target_fps
    SYSINFO/animations
```

The volatile view reads real Core values on demand. The four layer names
preserve ownership and disambiguate paths shared by drivers and services.
Exact service reads also support `/volatile/TODO/count` and similar shorthand.
`registry_list` under `/volatile` enumerates canonical layer paths and the two
native aliases. `/volatile/CLOCK/time_ms` is the current 32-bit boot age, not
wall-clock time. The existing unprefixed get/list and PVM1 API are unchanged.

The persistent view contains explicit, typed settings (not a copy of memory):

| Path | Type | Allowed values |
|---|---|---|
| `/persistent/IDENTITY/theme` | String | `LIGHT`, `DARK` |
| `/persistent/SYSINFO/target_fps` | Int | 10 through 60 |
| `/persistent/SYSINFO/animations` | Bool | true or false |

On an explicit write we update the real guest theme or existing checked SYSINFO
control. On cold boot, validated preferences are reapplied before the first
operator command. Headless WASM does not render a theme: the live theme flag is
visible at `/volatile/IDENTITY/theme`. Legacy PVM/control writes remain volatile;
never infer storage permission from the ability to change a runtime control.
The host-selected persistent preferences are separate from volatile current
values, so a temporary PVM change cannot silently alter the saved preference.

## Try it locally

```
sh build.sh runtime
sh build.sh fast
mkdir -p build/registry
node tools/runtime_job.cjs --request examples/runtime/registry-save.json build/registry/save.json --registry-state build/registry/node.prg
node tools/runtime_job.cjs --request examples/runtime/registry-read.json build/registry/read.json --registry-state build/registry/node.prg
cat build/registry/read.json
```

The second command starts a **new process and new WASM guest**. Theme, FPS and
animations survive; TODO and RAM files do not. The fresh boot EUID intentionally
changes as in the existing isolated Runtime. A different state path starts from
defaults. Without `--registry-state`, reads are allowed but persistent writes are
rejected. No storage is provisioned automatically. State files are local to the
trusted operator, not remote request-controlled. `--event`, mesh requests,
PERMANENT CONTACT, RADIO ADMIN and public PVM packages do not gain a write or
restore route. Existing remote/browser deployments are not modified by this lab.

## Backend and invariants

* Native 12-byte `PRG1` snapshot: version magic, theme, FPS, animations,
  reserved zero, little-endian FNV-1a checksum. Explicit encoding, no heap,
  credentials, raw registry dump or volatile values. Checksum detects accidental
  corruption, not malicious tampering. Trust the local host and filesystem.
* Decode validates every field and exact length before applying settings.
  Restore is one-shot during boot. Invalid snapshots reject the boot; the old
  file is never silently replaced. The operator can move it aside to recover
  defaults. Native operations 26–28 are Labs host operations, not Contract IDs.
* Trusted local host uses a mode-0600 exclusive lock, a same-directory temporary
  file, file fsync, atomic rename and directory fsync. No symlink reads; no
  non-regular or oversized snapshots. A persistent write is acknowledged only
  after save returns. If fsync after rename fails, the outcome may be uncertain;
  inspect the state before retrying. No implicit periodic flash writes.
* One state path per local node, one writer at a time; stale lock after process
  kill needs operator recovery after confirming the old writer is gone. It is not
  a distributed lock, secure vault, storage migration engine or persistent RF
  identity system. This POSIX backend is qualified on Linux only.
* Existing RTC, hardware providers, app files, mesh, Core pins and PVM contract
  grants are unchanged. Physical device storage and browser/iPad UI/IndexedDB
  backends are deliberately future qualification work, not simulated here.

FAST exercises schema rejection, corruption/truncation, backend locking,
separate process cold boots, isolated node stores, real TODO/RAM file loss,
legacy volatile PVM writes and actual restored Core controls. No cloud services
or new scheduler are required.

## Local qualification — 2026-12-27

Actual Clang/LLD 19.1.7 freestanding WASM (435,564 bytes), SHA-256
`0c4d97eab208212100be9cfdab68ec8199dd210e9ee83828bc7b3254b82a427b`.
Core `fac3bce1d87224370fe5f2c042545f73f8de8db7`, NEITH
`96804988a99f1d42095b894b96d19485ffdf7cf1`, both detached clean.
`sh build.sh fast` exited 0 with the real WASM present, including all existing
Runtime, NEITH, TODO, PC, RADIO ADMIN, FORTRESS, bridge and audio regressions.
The snapshot test rejected all 96 single-bit mutations and every truncated
length. Two separate example invocations took 7.36 and 7.87 ms from module
load to guest boot/restore (not process launch); the guests had distinct EUIDs.
The persisted record was 12 bytes. The second process reported:

```
PERSISTENT /persistent/IDENTITY/theme [STRING] = DARK
PERSISTENT /persistent/SYSINFO/target_fps [INT] = 45
PERSISTENT /persistent/SYSINFO/animations [BOOL] = false
VOLATILE /volatile/IDENTITY/theme [STRING] = DARK
VOLATILE /volatile/SYSINFO/target_fps [INT] = 45
VOLATILE /volatile/CLOCK/time_ms [INT] = 2
VOLATILE /volatile/TODO/count [INT] = 0
```

This is a local measured acceptance record, not a physical power-loss test,
remote deployment, CI result or latency guarantee. Each successful setter is
its own commit to disk, not a transaction across a batch; if a later command
fails, preceding saves remain committed.
