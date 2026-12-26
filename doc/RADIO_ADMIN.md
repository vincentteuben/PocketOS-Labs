# RADIO ADMIN — out-of-band PocketOS management over NEITH

A headless PocketOS controller sends authenticated management commands to a
separate remote PocketOS management mailbox. Both actually instantiate the
pinned freestanding WASM and call native NEITH TX/RX. The mailbox calls the
existing PERMANENT CONTACT supervisor only after successful native packet
decode and HMAC verification. The managed guest has its own persistent logical
EUID and separate RAM, as in PERMANENT CONTACT. No protected Core or contract,
NEITH implementation, bootloader, or RF changes. This is a Labs experiment,
not production security qualification.

## Why three guests?

```text
Controller (local WASM)
    | native NEITH unicast / opaque Radio bytes across private WSS
Mailbox (remote WASM, independent management EUID)
    | authenticated bounded application dispatcher
Supervisor -> managed remote WASM (A/B; independent target EUID)
```

Cold legacy NEITH boot resets transmit sequence and replay windows. The
management mailbox remains alive with its own EUID, memory and sequence
state across target reboot/update/rollback; the local controller remains
alive too. Thus an actual fresh target can reply via the management plane
without falsely claiming that the target's discarded RAM survived. The
mailbox is analogous to a small BMC, not a radio bridge to public networks.
All three guests die when their bounded WSS session closes.

## Authentication and wire profile v1

The existing Site remains owner-private; dispatch authenticates a browser
owner or an authorized per-Site service bearer. A same-origin WSS handshake
on `/radio-admin` accepts only `RADIO_HELLO` with controller EUID and optional
client-carried resume state. The server provisions one 256-bit random HMAC key
and 128-bit random session nonce over this authenticated TLS connection.
They live in memory only, never on Radio, in Git history, output, or resume
files. WSS carries **only binary opaque native Radio streams** thereafter.
There is no unauthenticated JSON admin execution on this route.

Each native NEITH payload consists of:

| Bytes | Field |
|---|---|
| 4 | Magic PRA1 |
| 1 | Direction: 1 request / 2 response |
| 1 | Reserved, must be zero |
| 4 | Big-endian sequence 1..64 (no wrap) |
| 1 + 1 | Fragment index / count |
| 16 | Session nonce |
| 1..164 | Strict UTF-8 message fragment |
| 32 | HMAC-SHA256 tag |

Maximum native payload 224 bytes. HMAC covers an explicit domain string,
actual source and destination EUIDs (canonical big endian), all header bytes
and fragment bytes. Receiver checks the real native packet source/destination
before application dispatch; rejects broadcasts or unsolicited packets.
Verification uses WebCrypto HMAC verify. Per-direction reassembly accepts only
strictly ordered fragments and exactly the next sequence; max 8 KiB per
logical message, 50 fragments, one outstanding command, 4 KiB per Radio wire
transfer. Requests are also subject to the existing strict 4 KiB PC admin
schema, fixed operation allowlist and native PVM limits. The client verifies
authenticated reply sequence, operation, controller/mailbox and managed
target identity. The session closes on forgery, replay, invalid fragment,
expiry or protocol fault. No key is granted based on unauthenticated EUID.
No confidentiality beyond TLS, no managed NEITH RC4 radio-profile
qualification, no persistent anti-replay state, no automatic public RF
execution. Physical RF requires a separate trusted provisioning design
(and appropriate managed NEITH authentication).

The control plane retains the original A/B verification and automatic
candidate rejection. INFO/PING/REGISTRY, PVM operations, RESTART, REBOOT,
UPDATE and ROLLBACK are carried as actual authenticated native NEITH
application messages; response fragmentation supports full status/digests
and audit. No arbitrary host shell, firmware URL or privilege changes.
No public exposure: do not make this Site public.

## Build and headless use

```sh
sh build.sh runtime
sh build.sh fast
# The exact deployed A/B package, using the original pinned A artifact:
node tools/permanent-contact/package.mjs /path/to/original/PocketOS.wasm build/radio-admin-worker
```

Use Python 3, websockets 16, Node 20+ (WebCrypto), and the compatible WASM in
build/runtime/PocketOS.wasm. The two-process local CLI uses a local JSON-lines
pipe between Python transport and Node native WASM peer; only actual Radio
byte streams cross WSS after bootstrap. No web interface is required.

```sh
# Obtain the existing owner-authorized per-Site credential via supported
# private service access. Supply it securely via stdin, not an argv or file.
python3 tools/radio-admin/client.py https://YOUR-PRIVATE-SITE.chatgpt.site \
    --acceptance build/radio-admin-proof.json

# Or use an explicit list of commands, e.g.
# [{"op":"INFO"},{"op":"REBOOT"},{"op":"UPDATE","slot":"B"},{"op":"ROLLBACK"}]
python3 tools/radio-admin/client.py https://YOUR-PRIVATE-SITE.chatgpt.site \
    --commands examples/runtime/radio-admin.json --resume-file build/radio-admin-state.json
```

The resume file is client-side, untrusted validated identity and slots; no
credential, key or guest RAM. The automated instance does not use or change
Vincent's iPad-local state. The headless client is a host CLI driving a real
PocketOS guest, not yet a native PocketOS graphical/console application.
There is no database, scheduled task, keepalive, public network ingress or
paid runner. Owner-private Site expiration and management session limits are
unchanged (free trial closes before February 1 CET; 5 minutes / 64 commands,
one radio-admin session per Worker isolate). No guarantee of globally
persistent compute. The earlier browser-based `/admin` remains intact.

## Acceptance

FAST: strict HMAC, source/destination, nonce/session/direction, forged tag,
replay and fragment order/size, bootstrap, origin and method; actual native
unicast/fragmentation, PVM restart, reboot, A/B update/rollback, fresh guest
memory, stable controller/mailbox, forged native packet with correct CRC,
replay with a fresh native sequence, wrong native sender and failed candidate.
No hardware acceptance is claimed.

[Permanent live acceptance transcript](benchmarks/2026-12-26-radio-admin/README.md):
19 successful authenticated commands, 147 native Radio frames, two live
negative rejections, original PC endpoint 11/11 after redeploy.
