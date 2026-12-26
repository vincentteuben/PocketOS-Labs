# Node TODO — PocketOS Labs

A tiny maintenance queue owned by each Runtime on Demand guest. Not a task
scheduler, shell or firmware updater. No task text is executed. The frozen
PocketOS Core, its contracts, and NEITH source pins are untouched.

- 6 entries, 1..24 printable ASCII bytes per title, monotonically increasing
  nonzero uint32 IDs scoped to the guest boot. Full or exhausted lists reject ADD.
- PENDING (initial), RUNNING, DONE, FAILED. SET explicitly changes state.
- Local heap-free store; deleted slots are reused but IDs are not reused.
- Volatile across guest destruction/reboot; fresh session keys and IDs per boot.
- Read-only producer telemetry `/TODO/count` and `/TODO/pending` is available via
  the registry and existing PVM1 service-get; PVM writes are denied. No new
  Contract IDs. Native Labs host commands mutate the list.

## Run

```sh
sh build.sh fast
sh build.sh runtime
sh build.sh runtime-test
node tools/runtime_job.cjs --request examples/runtime/todo.json build/todo.json
```

Local version 1 requests (or version 2 with a node label):

| Operation | Fields |
|---|---|
| todo_add | title |
| todo_list | none |
| todo_set | id, state |
| todo_remove | id |

The `todo.status` result is distinct from transport `ok`; check it for OK,
INVALID, FULL, MISSING, EXHAUSTED. LIST returns all live records in one response.

## NEITH

In a version 2 isolated mesh request, `todo_admin: [[1,3]]` authorizes node 1 to
manage node 3 (not the reverse). Up to 7 peers per instance; each pair is
directed and used once. Keys are generated from the trusted host's RNG and
installed through native boot-session provisioning, never supplied by a
request or via Radio. Without provisioning a node cannot issue or accept
network TODO operations.

Use `todo_remote` with `node`, `to`, and `command` (one local operation from the
table). Normal `mesh_tick` drives target execution and return traffic; only
the controller calls `todo_reply`. The latter returns null until a verified
reply arrives and then consumes it. One outstanding request/reply per
controller; `todo_cancel` abandons a lost response. TX acceptance is not
delivery confirmation. If the reply was lost, inspect with LIST rather than
blindly retrying ADD. A non-TODO packet is held for normal receive, preserving
its order; drain ordinary application traffic to allow the service to advance.

The isolated legacy NEITH profile is not itself authenticated. TODO reserves
the application prefix TOD1 on paired nodes. Each request and response is
authenticated with SipHash-2-4 (128-bit pair key, 64-bit tag), covering the
source and destination EUIDs, direction/action, monotonically increasing
sequence, and all payload bytes. Wrong peer, role, tag, EUID, duplicate or
stale sequence, and broadcast frames cannot mutate the target. A response
must also match the pending request. This is boot-session authentication,
not encryption, durable anti-replay, multi-party trust, or production radio
hardening. Titles are visible on the wire. The isolated host is trusted and
can access its own WASM memory; provisioning is never a network operation.
This is distinct from the existing RADIO ADMIN mailbox protocol.

## RADIO ADMIN

The existing authenticated mailbox/supervisor also accepts `TODO_ADD` (title),
`TODO_LIST`, `TODO_SET` (task, state), and `TODO_REMOVE` (task). The HMAC
envelope, authorization, replay protection and strict schema are unchanged;
the supervisor invokes the actual managed guest's native TODO operation.
For example: `[{"op":"TODO_ADD","title":"Check radio"},{"op":"TODO_LIST"}]`
as the headless client command list. A newly booted or rolled-back guest starts
empty. Older firmware without native TODO rejects these commands. Build a new
runtime and package both A/B variants from that binary before using TODO on a
private deployed endpoint. No deployment or remote service changes are needed
for local FAST tests.

Wire format (numbers little-endian): `TOD1 | action:u8 | seq:u32 | data | mac:u64`.
Responses set action bit 7 and include status byte then result. A list
record is ID:u32, state:u8, length:u8, title bytes. The maximum response frame
is 198 bytes, within the pinned 224-byte legacy NEITH payload. Local status
and the native C++ API use the same bounded result format.
