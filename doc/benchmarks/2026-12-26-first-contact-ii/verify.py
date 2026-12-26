#!/usr/bin/env python3
"""Verify the stored wire hashes and both endpoints' reported identities."""
import argparse
import hashlib
import json
import zipfile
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

# Optional private-archive preservation check. Do not copy the private origin
# into the public repo. The public JSON is exactly the original minus that
# field, plus two provenance fields.
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument("--private-zip",type=Path,help="Owner's original saved ZIP (optional)")
args=parser.parse_args()
if args.private_zip:
    original_zip=args.private_zip.read_bytes()
    assert hashlib.sha256(original_zip).hexdigest()=="9e8da31245725cb734ac75313383cab07a072a37299c42a8e14f4c0b65b69b40"
    expected={"proof.json","hello.bin","challenge.bin","response.bin","SHA256SUMS"}
    with zipfile.ZipFile(args.private_zip) as z:
        assert len(z.namelist())==len(expected) and set(z.namelist())==expected
        assert z.testzip() is None
        original=z.read("proof.json")
        assert hashlib.sha256(original).hexdigest()==proof["original_proof_sha256"]
        unredacted=json.loads(original)
        assert isinstance(unredacted.pop("remote_origin"),str)
        expected_public=dict(proof)
        assert expected_public.pop("private_origin_omitted") is True
        expected_public.pop("original_proof_sha256")
        assert unredacted==expected_public
        for name in ("hello.bin","challenge.bin","response.bin"):
            assert z.read(name)==(root/name).read_bytes()
        manifest={}
        for line in z.read("SHA256SUMS").decode().splitlines():
            sha,name=line.split(maxsplit=1)
            assert name not in manifest
            manifest[name]=sha
        assert set(manifest)==expected-{"SHA256SUMS"}
        for name,sha in manifest.items():
            assert hashlib.sha256(z.read(name)).hexdigest()==sha
    print("PASS original private ZIP, exact original proof, public redaction and all three wire files")
