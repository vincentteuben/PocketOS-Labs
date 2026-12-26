#!/usr/bin/env python3
"""Offline verification of the preserved live transcript (not a fresh test)."""
import json
from pathlib import Path
p=json.loads(Path(__file__).with_name("proof.json").read_text())
assert p["status"]=="PERMANENT_CONTACT_PASS"
c=p["commands"]
assert [r["op"] for r in c]==["HELLO","PING","REGISTRY","RADIO","VM_LOAD","VM_START","RESTART","REBOOT","UPDATE","HELLO","ROLLBACK"]
assert all(r["ok"] for r in c)
assert len({r["euid"] for r in c})==1
assert c[0]["euid"] in c[2]["text"]
assert c[3]["radio"]["tx"]>0 and c[3]["radio"]["rx"]>0
assert c[0]["boot_id"]==c[6]["boot_id"]
assert len({c[i]["boot_id"] for i in [0,7,8,9,10]})==5
assert [c[i]["revision"] for i in [0,7,8,9,10]]==[1,1,2,2,1]
assert c[0]["sha256"]==c[7]["sha256"]==c[10]["sha256"]
assert c[8]["sha256"]==c[9]["sha256"]!=c[0]["sha256"]
assert c[8]["state"]["previous"]=="A" and c[10]["state"]["previous"]=="B"
assert all(r["rtt_ms"]>0 for r in c)
print("PASS: preserved PERMANENT CONTACT transcript; no network")
