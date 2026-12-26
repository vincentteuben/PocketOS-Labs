# PERMANENT CONTACT — remote administration lab

A privately reachable, on-demand Worker endpoint instantiates the unchanged
freestanding PocketOS Core and NEITH ROD runtime. It is not a permanent
process or physical RF node. The same small JSON admin envelope is separate
from the WebSocket framing; future transports may reuse it but must establish
their own authentication. The NEITH diagnostic transfers actual native Radio
bytes between two isolated guests. Admin commands themselves are carried
over authenticated WSS, **not** over public NEITH or RF.

## iPad

Open the owner-private deployment while signed into the owner account.
Connect, INFO, NEITH test, then REBOOT. EUID remains stable and boot ID
changes. UPDATE chooses the alternate pre-packaged slot; native revision and
SHA-256 change. Disconnect, connect again, then ROLLBACK. For PVM, Demo package,
LOAD, START, TICK, RESTART; boot identity must not change.

An active session runs a real guest; closing it destroys RAM. The iPad's local
storage keeps the logical EUID, selected/previous slot and up to 50 log lines.
No database, storage cost or background task. This client record is untrusted
and validates only format and allowlisted slots; it is not an authentication
token, authoritative device registry, replay-resistant mesh identity or
cross-device persistence. Multiple independent tabs can boot the same logical
identity, so use one active management console. Never bridge it to public RF.

## Fixed admin protocol v1

Messages are JSON text, sequential IDs 1..65, at most 4 KiB per command.
Start with `{"id":1,"op":"HELLO","resume":null}`. To reconnect supply the
exact returned `state` object, not guest RAM. Every result includes status,
native guest boot identity, actual loaded firmware slot/revision, digest,
Core pin and NEITH pin, and remaining command budget.

| Operation | Parameters | Behavior |
|---|---|---|
| PING / INFO / UPTIME | none | Real native Core status/version and current guest age |
| REGISTRY | path | Read-only native registry get |
| LOG | none | Bounded current session management audit |
| VM_STATUS / VM_START / VM_TICK / VM_STOP / VM_OUTPUT | none | Existing native PVM lifecycle |
| VM_LOAD | hex (16–768 bytes) | Existing constrained native PVM package loader |
| RESTART | none | Stop, reload and start the last PVM package without Core reboot |
| REBOOT | none | Instantiate new real guest at current slot |
| UPDATE | slot A or B | Boot/verify alternate allowlisted candidate, atomically switch in session on success |
| ROLLBACK | none | Boot/verify previous allowlisted slot; swap slots on success |
| RADIO | none | Actual native NEITH challenge/response between isolated WASM guests |

Supervisor is outside the guest; it cannot grant PVM capabilities or execute
a host shell. Update never fetches a remote file, accepts arbitrary input WASM,
or rebases the Core. Candidate failure retains the old guest and old slot.
Reboot/update/rollback intentionally do not migrate ephemeral guest RAM.
Pinned artifact A is the original FIRST CONTACT II WASM. B adds only one
actual executable native function returning revision 2; not a complete new
OS release, but an independently valid binary exercising deployment/slot
switch and rollback. Future new firmware requires a trusted build plus
updated allowlist, reviewed hashes, boot verification and deployment.

## Build and acceptance

```sh
sh build.sh runtime
sh build.sh fast
# Reproduce the exact published Worker if the pinned original artifact is available:
node tools/permanent-contact/package.mjs /path/to/original/PocketOS.wasm build/pc/server
```

The build produces modules and a page, not a public Site. Only deploy to an
owner-private audience, with strict same-origin WSS and with no storage or
scheduler bindings. The original byte-identical artifact was preserved in
the previous private FIRST CONTACT II Site source. The published Worker used
A and B prepackaged and validated against SHA-256; regular CI uses locally
built runtime binary for same lifecycle regression. Native PC tests are
conditional on build/runtime/PocketOS.wasm, like existing Runtime FAST.
No large-scale stress workflow or remote issue queue is invoked.

The free test closes before February 1 CET. Session limit 5 minutes, 64
commands, 2 simultaneous sessions per isolate (not a global quota). No
automated keepalive or reconnect. No privileged operations, network in the
guest or public forwarding. Private deployment and login are essential
security boundaries; do not make public. Audit after a disconnect is
client-local only, not a tamperproof server log.

See [live acceptance archive](benchmarks/2026-12-26-permanent-contact/README.md).

## RADIO ADMIN extension

[Radio Admin](RADIO_ADMIN.md) uses a separate native NEITH management mailbox
and authenticated Radio application envelope on `/radio-admin`. The original
browser `/admin` protocol and local persistence do not change.
