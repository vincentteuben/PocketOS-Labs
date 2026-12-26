# FIRST CONTACT II — Cloudflare WSS transport

`index.js` imports the exact precompiled `PocketOS.wasm` as a Cloudflare
Worker Wasm module and exports the fetch handler in `service.mjs`.
The private hosted deployment must enforce service access (the original
used ChatGPT Sites' owner-private access boundary); do not expose this
test endpoint publicly. The endpoint accepts only a bounded binary challenge
on one WSS session and closes after a response or a 20-second deadline.
A previous HTTP-only route exists only for local regression use.

For authorized reproduction, deploy index.js, service.mjs and the original
WASM with SHA-256 8e10688e8394f2d7069e253c9eda7b79291db941b72ab28887020cf0b6710f48.
The original runtime artifact originated in Labs CI run 51887444120.
The worker is invoked only on demand; no persistent VM or database is needed.

`local_peer.cjs` uses Labs' original native ContactNode, no JS frame synthesis.
`run_ws.py` needs Python websockets 16 and Node.js; set `POCKETOS_WASM`
to the path to the exact pinned binary if it is not at build/runtime/PocketOS.wasm.
For the original private Sites transport, invoke from an authorized environment
with an existing service bearer credential on stdin:

```sh
python3 tools/first-contact-ii/run_ws.py https://YOUR-PRIVATE-SITE.chatgpt.site OUTPUT_DIR
```

Supply the bearer credential through a secure input mechanism; never commit
it or put it in a command-line argument. Do not execute against servers
without authorization. The current endpoint has a January 31, 2027 cutoff
because the project owner required a no-cost test. A new endpoint needs a
fresh authorization/cost review.

See the [verified archive](../../doc/benchmarks/2026-12-26-first-contact-ii/).
