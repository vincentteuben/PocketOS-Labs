#!/usr/bin/env python3
"""Check consistency of the immutable live transcript; no credential/network."""
import json,re,statistics
from pathlib import Path
root=Path(__file__).parent
p=json.loads((root/"proof.json").read_text())
assert p["status"]=="RADIO_ADMIN_PASS"
c=p["commands"]
assert [r["op"] for r in c]==["INFO","PING","UPTIME","REGISTRY","VM_STATUS","VM_LOAD","VM_START","VM_TICK","VM_OUTPUT","RESTART","VM_STOP","REBOOT","PING","UPDATE","INFO","ROLLBACK","PING","LOG","INFO"]
assert all(r["ok"] for r in c)
assert len({r["euid"] for r in c})==1
assert len({r["controller"] for r in c})==1
assert len({r["mailbox"] for r in c[:-1]})==len({r["local_boot_id"] for r in c[:-1]})==1
assert len({c[0]["boot_id"],c[11]["boot_id"],c[13]["boot_id"],c[15]["boot_id"],c[18]["boot_id"]})==5
assert c[9]["boot_id"]==c[0]["boot_id"]
assert c[12]["boot_id"]==c[11]["boot_id"] and c[14]["boot_id"]==c[13]["boot_id"] and c[16]["boot_id"]==c[15]["boot_id"]
assert [c[i]["revision"] for i in [0,11,13,15,18]]==[1,1,2,1,1]
assert c[0]["sha256"]==c[11]["sha256"]==c[15]["sha256"]==c[18]["sha256"]!=c[13]["sha256"]
assert c[0]["euid"] in c[3]["text"]
assert c[13]["state"]["previous"]=="A" and c[15]["state"]["previous"]=="B"
assert len(c[5]["TX"])>1 and len(c[0]["RX"])>1
assert sum(len(r["TX"]) for r in c)==21 and sum(len(r["RX"]) for r in c)==126
assert sum(f["bytes"] for r in c for f in r["TX"])==3092
assert sum(f["bytes"] for r in c for f in r["RX"])==32384
for r in c:
    assert r["rtt_ms"]>0
    for f in r["TX"]+r["RX"]:
        assert 0<f["bytes"]<=4096 and re.fullmatch(r"[a-f0-9]{64}",f["sha256"])
assert p["negative"]==[{"kind":"forgery","rejected":True,"close_code":1008},{"kind":"replay","rejected":True,"close_code":1008}]
pc=json.loads((root/"pc-regression.json").read_text())
assert pc["status"]=="PERMANENT_CONTACT_PASS" and len(pc["commands"])==11 and all(r["ok"] for r in pc["commands"])
print(f"PASS: 19 authenticated commands, 147 native frame records, five target boot identities, 2 live rejects; PC 11/11. Median {statistics.median(r['rtt_ms'] for r in c):.3f} ms.")
