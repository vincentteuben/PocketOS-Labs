# FIRST CONTACT II — external Cloudflare Worker
**PASS: 2026-12-26 03:35:34.949 UTC / 04:35:34.949 CET.**

An automatic Python/Node runner in the ChatGPT Linux execution environment
booted the exact same freestanding WASM from Labs CI run 51887444120 as
a private hosted Cloudflare Worker. One live authenticated WSS connection
carried native NEITH Radio bytes. The local guest received and verified the
remote EUID beacon, then sent the 32-byte nonce challenge; the same live
remote guest decoded it, responded and was released. The local guest
validated both addresses and nonce through native NEITH and the script
exited zero. No human action, GitHub-hosted CI or artifact relay was involved
in this successful contact. The historical CI artifact was only the source
of the immutable WASM binary.

| Measurement | Result |
|---|---|
| Local EUID | 1C:2A:53:68:F8:E3:3A:D5 |
| Remote EUID | 14:8A:B9:69:B5:45:68:BB |
| Local WASM/core boot | 7.348 / 3.122 ms |
| WSS connection, boot and beacon | 3370.689 ms |
| WSS challenge/response RTT | 29.919 ms |
| Radio streams | 56 / 197 / 141 bytes |
| Remote boot timing | Not measurable with Worker clock (reported zero) |
| Hosting | ChatGPT Sites production, Cloudflare Workers, owner-private |
| Hosted source commit | cc90c0f3793f13f54a82f2372de049abe776221b |

Distinct Cloudflare isolate identity was reported in both beacon and response;
the provider deployment status was separately succeeded. The exact Cloudflare
datacenter was not returned. Worker transaction logs were not available by
closeout. The test is not a cryptographic host attestation or RF test.
A first HTTP attempt received the beacon but failed on cross-isolate routing;
the WebSocket implementation fixed that. One binary message type compatibility
issue was fixed before the successful run. No missing or failed run is counted
as PASS.

Raw hello, challenge and response files are original test-runner outputs. The
public proof removes the owner-private Site hostname and records the original
proof SHA-256. No access credential is included. Check the files offline:

```sh
sha256sum -c SHA256SUMS
python3 verify.py
```

[Host and Worker source](../../../tools/first-contact-ii/).
The private deployment carries no storage, scheduled job, public access,
paid subscription or custom domain. Hosting is free through 2027-01-31 under
the documented Sites terms as of the test; no recurring traffic is configured.
The experiment endpoint rejects traffic after that date. No cost assertion
about later traffic or other account usage is made.

## Permanent preservation — sprint closeout

The original, unredacted evidence ZIP remains saved privately by the owner
as `PocketOS-FIRST-CONTACT-II-evidence.zip`. Its complete SHA-256 is:

`9e8da31245725cb734ac75313383cab07a072a37299c42a8e14f4c0b65b69b40`

The closeout verified its ZIP integrity, exact original proof hash, exact byte
agreement for all three Radio streams, and the lossless public redaction
(removal of the private origin only, plus provenance metadata). The original
private ZIP was not republished. For an authorized holder of that ZIP:

```sh
python3 verify.py --private-zip /path/to/PocketOS-FIRST-CONTACT-II-evidence.zip
```

[Acceptance card](../../../journal/2026-12-26_first-contact-ii_acceptance.md) ·
[Sprint crown and office journal](../../../journal/2026-12-26_first-contact-ii_journal.md).
No additional network or CI run was needed for this preservation check.
