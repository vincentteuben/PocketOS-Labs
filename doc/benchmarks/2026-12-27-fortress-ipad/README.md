# PERMANENT CONTACT / RADIO ADMIN / FORTRESS — owner acceptance closeout

**27 December 2026, 22:42 CET — owner accepted the V4 iPad console.**

Vincent: "Werkt prima!" The supplied screenshot shows a successful TODO_ADD
("Test taak!"), subsequent TODO_LIST, PING and UPTIME (21,655 ms). It is
evidence of actual owner interaction, not a simulated visual. The screenshot
does not show a manual reboot, update or rollback; those operations have
separate automated native acceptance below.

## Evidence chain

| Layer | Preserved result | Source |
|---|---|---|
| PERMANENT CONTACT | 11 commands across two remote sessions; five target boot identities; one logical EUID; A→B→A; RTT 22.234–38.643 ms | [Archived proof and offline verifier](../2026-12-26-permanent-contact/) |
| RADIO ADMIN | 19 authenticated commands, 21 TX / 126 RX actual native frames, 2/2 live policy rejects, median 36.623 ms; PC regression 11/11 | [Archived proof and offline verifier](../2026-12-26-radio-admin/) |
| FORTRESS V3 | 25/25 authenticated commands plus reconnect INFO, 27 TX / 220 RX native frames in main session, five live policy rejects; 25+1 signed receipts | Owner-private live evidence ZIP, verified below |
| FORTRESS local FAST | Real signed A/B firmware, reboot/restart/update/rollback; 656 single-bit mutations and 6 malformed lengths rejected | [Archived native FAST](../2026-12-26-fortress/) |
| FORTRESS V4 | Deployed source `da969c327dc27056219d721c4e22ebf0e987a845`; authorized GET /, JS and A.wasm HTTP 200; anonymous GET / 401; legacy /admin and /radio-admin 404 | Authenticated deployment verification, 27 December 2026 |
| Owner iPad V4 | TODO_ADD/LIST, PING, UPTIME accepted by maintainer | Screenshot and explicit owner feedback, 27 December 2026 |

The V3 live evidence recorded an initial test-harness assertion failure
(formatted EUID versus raw EUID); the corrected rerun passed, with no deploy
change required. V3 deliberately had no browser route. The owner reported
ERR_CONNECTION_RESET in the original Site preview; authenticated GET / was
independently observed returning HTTP 404. V4 restored the private browser
entry with its own controller identity, while keeping legacy admin routes
disabled. V4's local UI test passed nine native operations, signed receipts,
key capsule/import, asset hashes, shared gate and wrong endpoint rejection.

## Offline re-verification, 27 December

Original PERMANENT CONTACT and RADIO ADMIN SHA256SUMS and offline verifier
both passed. FORTRESS local FAST transcript SHA256SUMS passed. All nine
entries in the original private live-evidence archive passed SHA256SUMS.
Using the repository audit verifier and original saved expected heads,
both FORTRESS signed receipt chains were verified again (25 + 1).
No live connection was required for these checks.

Original owner-private ZIP SHA-256:
`ab17b633e21e3248833ac80ab48ef4630ac5e31b1ad33488082e5dc2409ed8f8`.

Main-session independent expected audit head:
`cc580248b1fb0cae64f2eb73634791dd6476778703107008ecbcaa94828e40c8`.

Reconnect independent expected audit head:
`29d2f0440cc60718d4d5fbcb782ff27dcbacc950842f4fbc6250e6ca0423e712`.

Original iPad screenshot SHA-256:
`5fc233d6e7d75b48c649985c4696d326a8c870c81ef42c11702bfd9971b14e65`.

The ZIP and screenshot remain in the owner's private saved files. They
are not copied into a public Git repository. This page intentionally
excludes private origin, identity pins, owner tokens, pairing codes,
private keys, internal audit contents and unrelated screenshot data.
A hash is an integrity reference, not a substitute for the private
original or a cryptographic proof of the owner screenshot's provenance.

## What this does and does not establish

The automated tests use the real freestanding WASM guests and native
NEITH frames through virtual radio transport. WSS is the carrier, not RF.
The V4 browser produces a real local controller guest; its remote target
has session-scoped RAM. The V3 and V4 releases use signed slots A/B
(actual executable revisions 1/2, not two independent PocketOS releases).
The term "permanent contact" denotes the hosted entry point, not an
always-running guest, persistent registry, or unlimited hosting guarantee.

The service is owner-private, with bounded sessions and a free-test cutoff
before February 2027. No database or paid resource was created by these
sprints. No hardware RF acceptance or independent penetration certification
has been claimed. No physical iPad manual reboot/update/rollback result
was inferred from the screenshot.

Core RC1 pin `fac3bce1d87224370fe5f2c042545f73f8de8db7`; Contracts and NEITH
were not changed for this archival closeout. No runtime source, production
configuration, Site credentials, paid job or new deployment changed.
