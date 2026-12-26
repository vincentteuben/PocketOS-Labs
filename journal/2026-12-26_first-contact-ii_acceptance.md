# FIRST CONTACT II — acceptance card

**PASS — 26 December 2026, 04:35:34.949 CET.**

[Permanent public evidence](../doc/benchmarks/2026-12-26-first-contact-ii/) ·
[Transport source](../tools/first-contact-ii/) ·
[Original FIRST CONTACT acceptance](2026-12-26_first-contact_acceptance.md).

| Measure | Observed |
|---|---|
| Local environment | Node.js on Linux |
| Independent remote environment | Private Cloudflare Worker |
| Local EUID | `1C:2A:53:68:F8:E3:3A:D5` |
| Remote EUID | `14:8A:B9:69:B5:45:68:BB` |
| WASM digest | Identical on both guests |
| Live WSS connect, boot and beacon | 3370.689 ms |
| WSS challenge/response RTT | 29.919 ms |
| Radio streams | 56 + 197 + 141 = 394 bytes |
| User intervention during the test | None |
| Result | FIRST_VIRTUAL_CONTACT_II |

A local guest verified the remote NEITH beacon, sent a fresh challenge, and
verified the reply from the same live remote guest across one WSS connection.
The complete automatic runner exited zero. The earlier failed cross-isolate
HTTP attempt is not included in the pass. There was no artifact relay and
no GitHub-hosted CI involvement in the successful contact (the original CI
artifact supplied the pinned guest WASM).

The **29.92 ms** measurement is the WSS challenge/response round trip, not
full external boot latency. The remote boot timer reported zero and is not
a valid boot time. The physical locations of both environments were not
established; this is virtual contact over a hosted internet connection,
not RF or cryptographic host attestation. Worker logs had not been returned
by the original closeout.

Frozen RC1 Core, Contracts and NEITH are unchanged. The private endpoint has
no schedule or database, and a 31 January 2027 cutoff. No extra hosting
purchase was made. The endpoint is not a permanent public mesh.

The permanent public evidence and private original ZIP were cross-verified
at sprint closeout. No further CI run or remote traffic was needed.

![FIRST CONTACT II sprint crown](2026-12-26_first-contact-ii_sprint_crown.png)
