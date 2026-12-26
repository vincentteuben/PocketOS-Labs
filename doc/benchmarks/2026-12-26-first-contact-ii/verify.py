#!/usr/bin/env python3
"""Verify the stored wire hashes and both endpoints' reported identities."""
import hashlib
import json
from pathlib import Path
root=Path(__file__).resolve().parent
proof=json.loads((root/"proof.json").read_text())
assert proof["status"]=="FIRST_VIRTUAL_CONTACT_II"
l,r=proof["local"],proof["remote"]
assert l["euid"]==r["local_euid"]
assert l["euid"]!=r["remote_euid"]
for v in [l["euid"],r["remote_euid"]]:
    euid=bytes.fromhex(v.replace(":",""))
    assert len(euid)==8 and 0<int.from_bytes(euid,"big")<2**64-1
assert l["wasm_sha256"]==r["wasm_sha256"]=="8e10688e8394f2d7069e253c9eda7b79291db941b72ab28887020cf0b6710f48"
assert r["core_commit"]=="fac3bce1d87224370fe5f2c042545f73f8de8db7"
assert r["neith_commit"]=="96804988a99f1d42095b894b96d19485ffdf7cf1"
assert r["provider"]=="cloudflare-worker" and r["status"]=="responded"
assert len(bytes.fromhex(r["nonce"]))==32
for name in ("hello","challenge","response"):
    b=(root/(name+".bin")).read_bytes()
    assert {"bytes":len(b),"sha256":hashlib.sha256(b).hexdigest()}==proof["wire"][name]==r["wire"][name]
    print("PASS",name,len(b))
print("PASS evidence integrity; this is not a new network test or independent host attestation.")
