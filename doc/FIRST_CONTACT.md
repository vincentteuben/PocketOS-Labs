# Operation FIRST CONTACT

The existing Runtime on Demand FAST workflow automatically starts two endpoint
jobs after a relevant push to Labs main and a successful runtime build/FAST.
The endpoint jobs download the **same immutable Clang freestanding WASM**
artifact. Each boots exactly one PocketOS instance with its own EUID and keeps
that guest alive through the entire handshake. No user dispatch, service,
tunnel, server, ingress port, or credentials inside the guest.

## Protocol

```text
remote runner                         local runner
boot PocketOS R                       boot PocketOS L
read /IDENTITY/euid                   read /IDENTITY/euid
NEITH broadcast R    ---- raw Radio ----> NEITH receive
                     (artifact mailbox)
                        <--- raw Radio ---- NEITH unicast challenge (32-byte nonce)
NEITH receive challenge
NEITH unicast reply  ---- raw Radio ----> NEITH receive + verify
                                      FIRST_VIRTUAL_CONTACT
```

The workflows relay opaque byte files (max 4096 bytes) via immutable, run- and
attempt-scoped GitHub Actions artifacts. Both directions use the existing
guest radio_tx/radio_rx imports. Only the actual pinned NEITH guest encodes,
decodes, addresses and validates Radio/NWK frames; no synthetic packets,
source addresses, JS network routing or EUID reassignment.

The app-layer beacon is PFC1 + type 1 + EUID (8 bytes big-endian). Challenge
and response are PFC1 + type (2 or 3) + remote EUID (8) + local EUID (8) +
32 unpredictable nonce bytes. This is a liveness test in a trusted CI run,
not cryptographic peer authentication. No public remote command interface.
The mailbox is intentionally store-and-forward over HTTPS, not a live socket,
and round-trip includes artifact uploads, downloads and bounded polling.

## Pass criteria and evidence

- Actual registry EUID equals the native NEITH address.
- Remote's received NWK packet reports local EUID and its own destination.
- Local receives the beacon from the remote EUID, not itself, and the reply
  to its own address echoes exactly the challenge and both EUIDs.
- Different run-salted SHA-256 fingerprints of Linux kernel boot IDs establish
  separate boot environments within the trusted GitHub-hosted CI context;
  both endpoints report the same WASM hash, frozen Core and NEITH pins.
- Both reports agree on exact raw wire sizes and SHA-256 digests, run attempt,
  nonce and EUIDs. Only then is proof.json written with FIRST_VIRTUAL_CONTACT.

The local endpoint publishes `PocketOS-FIRST-VIRTUAL-CONTACT-<attempt>`
with proof.json, all three raw radio streams and remote-evidence.json. Its
GitHub job summary shows the two actual addresses and measured RTT.
The transfer artifacts expire after one day, proof after seven days.
The matrix jobs use a five-minute deadline; each artifact wait is bounded
and there is no scheduled job or automatic retry loop after failure.
No 1000-node benchmark or new dependency is required to exercise contact.

FAST checks bounds, nonce/address validation, wrong host/hash/attempt
rejection, wire digests, real WASM beacon/challenge/reply and replay rejection
when the runtime is present. The in-process FAST regression is **not** the
cross-host proof; that requires both matrix jobs running on separate hosts.
The "local" role is the local endpoint of the automatic CI test, not a user's
physical iPad or laptop. Neither hardware RF acceptance nor a continuously
running internet radio is asserted. RC1, the Contracts and NEITH stay frozen.
