# POCKETOS FORTRESS — Labs, private management v2

The frozen RC1 Core, Contracts, native Runtime on Demand and NEITH source pins
are unchanged. FORTRESS is a separate, opt-in private management package,
not an upgrade to public RF or a general encrypted NEITH network. It reuses
the existing native controller/management mailbox/target guests, the typed
Supervisor and the native TODO service. Only the peers' trusted host adapters
perform cryptography using WebCrypto. No cryptographic primitive is implemented
in PocketOS Core.

## Threat model and controls

| Threat | Control |
|---|---|
| Spoofed controller or server | Separate owner-provisioned P-256 ECDSA public-key pins, mutual signed handshake |
| Guessing a node EUID | 64-bit EUID derived from SHA-256 of pinned public key; authorization uses the full fingerprint and signature, not the address |
| Passive Radio interception | AES-256-GCM encrypted application fragments; no plaintext commands or session keys on Radio |
| Tampering, reflection, reorder, duplicates | AEAD binds transcript, true source/destination EUID, direction, sequence and exact fragment header. Strict ordered reassembly |
| Old encrypted command across reboot/session | Same mailbox retains counters through target reboot; next session has fresh randomness, ephemeral P-256 ECDH and HKDF-derived keys; old ciphertext/proof rejected even in a fresh native Radio frame |
| Unapproved firmware | Independent offline signer; fixed A/B signed SHA-256 manifest, explicit expected release digest, exact bytes verified before packaging; native executable revision checked before switch |
| Modified or truncated log | Server-signed hash-chained receipts bind request/result digests, session, sequence, EUID and boot ID; client retains log and expected head |
| Unbounded work | One session per isolate, 6 successful admissions/minute per isolate, 10 s handshake, 5 min session, 64 commands, 4 KiB wire frame, 8 KiB logical message, bounded queue and total input/output/frame budgets |
| Legacy protocol downgrade | FORTRESS package has only `/fortress`; neither browser `/admin` nor legacy `/radio-admin` is exposed |
| Unsafe remote code | Same frozen PVM1 permission, capability, memory and instruction limits; no host shell, binary upload or arbitrary firmware URL |

A request is not dispatched until it has passed owner-private hosting,
controller proof, native NEITH decode/address verification, AEAD authentication,
ordered reassembly and strict Supervisor schema. The remote management mailbox
remains independent from the replaceable managed guest. The target's derived
identity remains the same after reconnect/reboot. The default initial slot is A;
UPDATE/ROLLBACK may only select the approved signed A/B slots within a session.

### Handshake and wire format

1. Owner-private WSS on `/fortress` receives a signed server challenge with a
   fresh nonce, ephemeral ECDH public key, expected controller fingerprint,
   expected release digest, derived target EUID and new mailbox EUID.
2. Controller verifies all independent pins before sending a signed proof
   binding that challenge hash and its own ephemeral ECDH public key.
3. Server verifies the pinned controller and fresh challenge before any
   guest boots. It replies with a signed transcript confirmation.
4. HKDF-SHA-256 derives separate request and response AES-256-GCM keys from
   ephemeral ECDH and the transcript hash. These keys are never sent.
5. Native NEITH unicasts carry `PFT1 | direction | reserved | sequence:u32 BE |
   index:u8 | count:u8 | ciphertext | GCM tag:16`. AAD includes the complete
   header, transcript hash and actual native source/destination addresses.
   IV is 96 bits encoding direction, sequence and fragment index; each
   directional key has a strictly increasing seal counter. Max 224 native
   payload bytes, 196 plaintext bytes per fragment, 42 fragments, 8 KiB total.
   Any authentication or protocol failure closes the session; no retry with
   weakened authentication. A lost receipt may mean a command already ran;
   inspect state rather than blindly repeating a mutation.
6. Each encrypted result includes a signed receipt. The client verifies
   its target, request/result hash, sequence and previous receipt hash before
   reporting it. A local file is flushed and fsynced after each accepted reply.

## Offline key ceremony and packaging

No production credentials or deployment are created by FAST. Generate the
three independent identity/signing keys in a trusted directory **outside
Git**, back them up securely, and keep the release signing key offline.
Private key files are written owner-only, and the packager only consumes
public pins and the signed manifest. Do not copy any private key into the
deployment bundle.

```sh
sh build.sh runtime
# Build the two real Labs A/B variants (B is the existing revision-2 demo).
node tools/permanent-contact/releases.mjs build/runtime/PocketOS.wasm build/fortress-slots
umask 077
mkdir -p "$HOME/.pocketos-fortress"
K="$HOME/.pocketos-fortress"
node tools/fortress/provision.mjs keygen "$K/server"
node tools/fortress/provision.mjs keygen "$K/controller"
node tools/fortress/provision.mjs keygen "$K/release"

# On the trusted release-signing station, review the exact binaries first.
node tools/fortress/provision.mjs sign build/fortress-slots/A.wasm \
  build/fortress-slots/B.wasm "$K/release.key" "$K/signed.json"
# Pin the printed releaseDigest independently; do not silently accept new pins.
node tools/fortress/provision.mjs pack build/fortress-slots/A.wasm \
  build/fortress-slots/B.wasm "$K/signed.json" APPROVED_RELEASE_DIGEST \
  "$K/server.pub" "$K/controller.pub" "$K/release.pub" build/fortress-package
```

The packager refuses altered bytes, wrong signatures, wrong manifest pins,
unexpected executable revisions, invalid packages and existing output
directories. It verifies both exact A/B binaries **before** writing them.
The Worker imports those precompiled modules and independently verifies the
signed manifest at startup. The imported module is opaque: runtime cannot
hash its original bytes. Trust the verified packaging/deployment chain.
This is not hardware secure boot or remote attestation. B only adds the
existing executable test revision; not a new independent OS release.

For an authorized future hosting deployment, require owner-private audience
and a real secret binding `FORTRESS_IDENTITY_PKCS8` containing the server's
PKCS8 hex, provisioned outside Git/source. If the host cannot supply a secret
binding, **do not deploy**. The server refuses to run without the matching
key. No keys are generated on the hosted endpoint. Use the existing free
experiment cutoff; do not opt into paid resources.

The headless client uses the locally verified A binary and independently
pinned public package configuration, an owner-authorized per-Site service
credential on stdin, and the private controller key file. Example:

```sh
# commands.json: [{"op":"INFO"},{"op":"TODO_LIST"},{"op":"REBOOT"}]
python3 tools/fortress/client.py https://YOUR-PRIVATE-SITE.chatgpt.site \
  build/fortress-package "$K/controller.key" commands.json run-audit.jsonl
# Preserve the final printed head securely, independently of the audit file.
node tools/fortress/provision.mjs audit-verify build/fortress-package/config.json \
  run-audit.jsonl EXPECTED_FINAL_HEAD
```

The audit log is owner-only and may contain private command parameters and
results. Do not publish it. Verification without an independent expected head
checks signatures and chain consistency but cannot detect tail truncation.

## FAST and limitations

```sh
sh build.sh fast
# Full native acceptance when build/runtime/PocketOS.wasm is present.
sh build.sh runtime-test
```

Tests use ephemeral in-memory test identity keys, actual WebCrypto primitives,
both genuine WASM slots, native NEITH TX/RX, the existing TODO and Supervisor
routes, and a local Worker-route shim. They reject altered manifest/binary,
wrong controller, forged challenge or READY, expired or reused proof,
wrong direction/address/key, altered encrypted fragment, replay within a
session and across a new session, altered receipt/result, audit truncation
with retained head, plaintext downgrade, excessive admissions/bytes and
concurrent sessions. No live external test or independent penetration test
is represented as completed.

There is no database, paid service, new background job or public RF exposure.
No persistence of guest RAM/slot selection across sessions; the deployment
package, not client-supplied resume state, determines the boot identity and
approved release. Replay protection uses authenticated fresh sessions, not a
durable monotonic counter, and assumes a trustworthy host and RNG. Deliberate
rollback between approved slots remains allowed; remove an insecure slot in
a new pinned signed release. A compromised hosting account, deployment,
server key, or controller key is outside this trust model. Full revocation,
multitenant authorization, global DoS/quota enforcement, full-network
end-to-end encryption, durable audit anchoring, and physical RF/security
qualification remain separate work. The old PERMANENT CONTACT and RADIO ADMIN
deployment/source remain unchanged until an explicitly authorized deployment.
