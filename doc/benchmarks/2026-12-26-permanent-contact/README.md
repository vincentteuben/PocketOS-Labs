# PERMANENT CONTACT — live acceptance
**PASS: 2026-12-26 20:13:04 UTC / 21:13:04 CET.**

One owner-authenticated Linux test runner connected to the private hosted
Cloudflare Worker over live WSS, executed 11 commands in two sessions and
verified actual native WASM state. The original guest is the exact previous
FIRST CONTACT II artifact (A). B is a deterministic Labs-only binary extension
that adds the executable `pc_revision() -> i32 { return 2; }` export; all
pre-existing code is unchanged. This tests real firmware slot switching,
not a new Core release. No arbitrary firmware uploads or fetched URLs.

- Native registry EUID matched the actual boot EUID.
- Native NEITH challenge and response passed (59 / 102 Radio bytes).
- PVM LOAD, START, RESTART passed on the same core boot.
- REBOOT instantiated a new guest with a fresh boot identity.
- UPDATE booted B, changed digest and native executable revision.
- Closing and reconnecting with the client-carried state booted B again,
  not a resurrected Worker/global object.
- ROLLBACK booted A with a new boot identity.
- **One EUID, five distinct guest boot identities.**
- WSS command round trips: **22.234–38.643 ms** (runner monotonic clock).
  Worker-internal NEITH timing reported zero; not a valid native RTT.

Artifact A: `8e10688e8394f2d7069e253c9eda7b79291db941b72ab28887020cf0b6710f48`
Artifact B: `1bb0a527ca9c0bf5518233e245240ae1a22c73ddc045c2355159f42139ca7802`

Private published source revision: `f206395cd4ee60bacdc2dbca2a6edabe24ff0c20`.
Deployment status: succeeded; owner-only custom audience (one allowed user).
The public proof contains no private Site origin, token or credential.
Actual iPad interaction is the remaining maintainer acceptance, not inferred
from this WSS test.

Verify archive:
```sh
sha256sum -c SHA256SUMS
python3 verify.py
```

Local FAST included native runtime, mesh, original first contact and new PC
tests using the original pinned A. Candidate failure preserves the old guest
and slot automatically; duplicate command sequence, invalid schema, foreign
browser origin and exhausted budget are rejected.

No database, R2, program upload persistence, paid runner, scheduled task,
public endpoint, RF, or continuously running guest. Browser localStorage
preserves the small resume record and audit across sessions on that device;
another browser/device has a different logical node unless the resume state
is intentionally transferred. This is not trusted durable server storage
or global identity attestation. The private site rejects after the free
test window, 2027-01-31 23:00 UTC. No fees or hosting beyond that window are
guaranteed. The public evidence does not require the live service to verify.
