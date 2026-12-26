# FIRST CONTACT — permanent evidence archive

26 December 2026, 03:01:10.814 UTC (04:01:10.814 CET).

Original public [CI run 51887444120](https://github.com/vincentteuben/PocketOS-Labs/actions/runs/51887444120), attempt 1, Labs source commit [c2ffc48](https://github.com/vincentteuben/PocketOS-Labs/commit/c2ffc487cd34b9afc40fc49c1ebf0d05d1b9a8ce).
Artifact ID 17887808940: **PocketOS-FIRST-VIRTUAL-CONTACT-1.zip**. The ZIP is the exact downloaded original, not a reconstruction; its SHA-256 was checked against GitHub's artifact metadata. The archive is checked into Git so it survives Actions artifact expiry. Vincent approved permanent preservation of the complete public proof.

- [Original artifact](PocketOS-FIRST-VIRTUAL-CONTACT-1.zip) — original hello, challenge and response Radio bytes, proof JSON and independent remote runner evidence.
- [Proof JSON](proof.json) — byte-identical copy of the ZIP's out/proof.json.
- [SHA256SUMS](SHA256SUMS) and [offline verifier](verify.py) — standard-library Python 3, no network or new CI run.
- [Acceptance card](../../../journal/2026-12-26_first-contact_acceptance.md) and [sprint journal](../../../journal/2026-12-26_first-contact_journal.md).

```sh
cd doc/benchmarks/2026-12-26-first-contact
sha256sum -c SHA256SUMS
python3 verify.py
```

This checks artifact integrity and internal agreement of runner evidence, pins,
EUIDs, challenge nonce and wire hashes. It does not independently attest the
runners, re-execute NEITH, or establish cryptographic peer authentication.

The two hosted runners instantiated the same freestanding WASM independently.
The artifact service was a bounded store-and-forward relay carrying actual
NEITH Radio bytes, not a physical radio or a direct real-time socket. No human
intervention was required in the test. The local role was another CI runner,
not Vincent's personal device. RC1 Core and NEITH remained pinned.
