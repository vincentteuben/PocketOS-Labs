# RADIO ADMIN — live automatic acceptance

**PASS — 26 December 2026 20:48:57 UTC / 21:48:57 CET.**

One local freestanding WASM controller in the Linux execution environment
and one independent remote freestanding WASM management mailbox on the
existing owner-private Cloudflare Worker exchanged actual native NEITH
Radio bytes over WSS. The mailbox dispatched management requests only
after native decode, address validation, HMAC verification, sequence
validation and bounded reassembly. The managed remote PocketOS guest was
independent of the mailbox. All operations and the two abuse cases were
automatic; no web UI, maintainer interaction, persistent database or
additional service/paid job was required.

| Measurement | Result |
|---|---|
| Logical managed target EUID | `9B:1B:83:41:F8:D5:44:B2` |
| Local controller EUID | `15:F9:DE:AF:0B:7C:CE:31` |
| Remote mailbox EUID (first session) | `0B:7C:AA:5C:FB:CE:52:3E` |
| Authenticated successful commands | 19 |
| Request / reply native Radio frames | 21 / 126 |
| Request / reply actual Radio bytes | 3,092 / 32,384 |
| Round-trip minimum / median / maximum | 31.593 / 36.623 / 89.080 ms |
| Cold target boot identities | 5 (initial, reboot, update, rollback, reconnect) |
| Forgery / application replay live rejection | 2/2 (WSS close 1008) |
| Original PC endpoint regression after publish | 11/11 |

The initial controller guest and mailbox guest stayed alive through RESTART,
REBOOT, UPDATE and ROLLBACK. PVM restart retained the managed guest boot
identity; reboot replaced it; update verified executable revision 2 and
pinned B digest; rollback returned executable revision 1 and pinned A
digest. PING/INFO after every operation proved contact. The reconnect used
the exact returned client-carried target state and booted a fresh guest
with the same managed EUID and slot A. The final INFO RTT includes an
ordinary fresh session's command, not the WebSocket handshake.

Long PVM package upload fragmented into three actual requests; full replies
also fragmented. Live forgery used a native unicast with a wrong HMAC key.
Live replay re-encoded an already accepted logical sequence in a *fresh*
native Radio frame. The live connection closed with policy code 1008; the
local actual-WASM replay regression separately verifies the application-level
sequence rejection after native receipt. FAST also verifies tampered data, wrong sender,
session/direction mismatch, malformed fragment order, candidate failure
retention, and existing native/mesh/PC regressions. Replay protection is
session-scoped, not persistent RF mesh anti-replay.

Firmware A and B unchanged from PERMANENT CONTACT. Private deployed source
revision `f7141b8187eb0fe53fe3cecfc4a78489d143f095`. Published successfully
with one owner-only audience member; no payer resources or background job
created. The prior PERMANENT CONTACT site UI and /admin route remain intact.
Core, Contracts, pinned NEITH remain unchanged.

`proof.json` contains the exact client observations, operation results and
SHA-256/length of every exchanged Radio byte stream. It intentionally does
not store ephemeral session keys, bearer credentials, private origin, raw
payloads or a means to replay them. `pc-regression.json` is the separately
observed post-deploy WSS run of the existing PC test. The offline verifier
checks transcript consistency and hashes, not cryptographic re-execution of
the original exchange.

```sh
sha256sum -c SHA256SUMS
python3 verify.py
```

See [protocol and headless operation](../../RADIO_ADMIN.md). No physical RF
or long-lived production security certification is implied.
