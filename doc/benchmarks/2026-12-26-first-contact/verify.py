#!/usr/bin/env python3
"""Offline integrity and consistency check of the original public CI artifact."""
import hashlib
import json
from pathlib import Path
from zipfile import ZipFile

ROOT = Path(__file__).resolve().parent
ARCHIVE = ROOT / "PocketOS-FIRST-VIRTUAL-CONTACT-1.zip"


def sha(data):
    return hashlib.sha256(data).hexdigest()


def require(condition, label):
    if not condition:
        raise SystemExit("FAIL: " + label)


require(sha(ARCHIVE.read_bytes()) ==
        "62ec89c00fcd347c7c4cba32a6443541c960616c5868cdaf462b013d9426c7d4",
        "original GitHub artifact SHA-256")
paths = {"hello": "in/hello.bin", "challenge": "out/challenge.bin",
         "response": "in/response.bin"}
with ZipFile(ARCHIVE) as z:
    expected = set(paths.values()) | {"out/proof.json", "in/remote-evidence.json"}
    files = [f.filename for f in z.infolist() if not f.is_dir()]
    require(len(files) == len(expected) and set(files) == expected, "ZIP layout")
    proof_bytes = z.read("out/proof.json")
    require(proof_bytes == (ROOT / "proof.json").read_bytes(), "exact proof copy")
    proof = json.loads(proof_bytes)
    local, remote = proof["local"], proof["remote"]
    require(remote == json.loads(z.read("in/remote-evidence.json")),
            "independent remote evidence matches")
    require(proof["status"] == "FIRST_VIRTUAL_CONTACT", "contact status")
    require(local["status"] == "verified" and remote["status"] == "responded",
            "verified challenge/response")
    for field in ("run", "attempt", "core_commit", "neith_commit", "wasm_sha256", "nonce"):
        require(local[field] == remote[field], field)
    require(local["run"] == "51887444120" and local["attempt"] == "1", "run identity")
    require(local["wasm_sha256"] ==
            "8e10688e8394f2d7069e253c9eda7b79291db941b72ab28887020cf0b6710f48",
            "WASM pin")
    require(local["core_commit"] == "fac3bce1d87224370fe5f2c042545f73f8de8db7",
            "frozen Core pin")
    require(local["neith_commit"] == "96804988a99f1d42095b894b96d19485ffdf7cf1",
            "NEITH pin")
    require(local["runner"] != remote["runner"] and
            local["host_boot_fingerprint"] != remote["host_boot_fingerprint"],
            "distinct runner and host boot fingerprints")
    ids = [bytes.fromhex(x["euid"].replace(":", "")) for x in (local, remote)]
    require(all(len(x) == 8 and any(x) for x in ids) and ids[0] != ids[1],
            "distinct nonzero 64-bit EUIDs")
    require(local["remote_euid"] == remote["euid"] and
            remote["local_euid"] == local["euid"], "mutual EUID recognition")
    for name, path in paths.items():
        raw = z.read(path)
        got = {"bytes": len(raw), "sha256": sha(raw)}
        require(got == local["wire"][name] == remote["wire"][name],
                name + " byte evidence")
        print(f"PASS {name}: {len(raw)} bytes, SHA-256 {got['sha256']}")
print("PASS original ZIP, exact proof, remote evidence, pins, independent identities")
print("Offline integrity verified; this does not replay NEITH or attest the runners.")
