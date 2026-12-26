# FORTRESS — local full FAST acceptance

**PASS — 26 December 2026.**

The real freestanding WASM artifact from the previously successful Node TODO
CI run ([52007531647](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/52007531647),
artifact 17935038274) was downloaded and SHA-256 checked against that run's
observed A digest. This sprint does not alter native Core, runtime, Contracts
or NEITH sources, so using those exact bytes avoids another build/runner.

| Input | SHA / size |
|---|---|
| A SHA-256 | `2cadd4318ce5f8a2ab9350d6014b978bf68ea8d01e35c5be4ca9c7bb52182094` |
| A length | 431844 bytes |
| B SHA-256 (existing executable revision-2 test variant) | `78c77fcfa307d118e213b6aa93b7d45da883ca5f6b4efc8482298dfb7ae73a6a` |
| B length | 431869 bytes |
| Frozen Core | `fac3bce1d87224370fe5f2c042545f73f8de8db7` |
| Frozen NEITH | `96804988a99f1d42095b894b96d19485ffdf7cf1` |
| Runtime | Node v24.24.0, local Linux |

`sh build.sh fast` completed with exit 0. [PASS lines](fast-pass.txt)
are the filtered local test output. The suite exercised genuine native
NEITH frames from separate controller, mailbox and managed WASM guests,
including the actual headless peer subprocess with an offline verified
package. The Worker route was tested using an in-memory WebSocketPair shim,
not a real hosted Worker. Rejected all 656 possible single-bit mutations of
one complete encrypted command payload and six malformed lengths. Same-session
and fresh-session replay used new native Radio frames, so rejection was not
merely the legacy NEITH duplicate filter. The offline audit verifier rejected
truncation against the independent expected head.

Full existing runtime/mesh/TODO/PC/RADIO ADMIN regressions passed. Only test
keys were used; no server or release signing secret is in this archive.
No new cloud resource, hosted endpoint, live penetration test, persistent
database or paid runner was used. This is adversarial local acceptance, not
independent penetration certification or physical RF qualification. The
existing deployed service was left untouched. Production key ceremony,
trusted packaging and authorized deployment remain distinct.

Verify the PASS transcript integrity:
```sh
sha256sum -c SHA256SUMS
```
