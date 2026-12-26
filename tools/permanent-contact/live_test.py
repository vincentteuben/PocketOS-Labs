"""Authorized one-shot WSS acceptance, no background workload.
Credential on stdin only. Private Site URL is not stored in evidence.
"""
import asyncio, json, os, pathlib, ssl, sys, time
from websockets.asyncio.client import connect

A = "8e10688e8394f2d7069e253c9eda7b79291db941b72ab28887020cf0b6710f48"
B = "1bb0a527ca9c0bf5518233e245240ae1a22c73ddc045c2355159f42139ca7802"
DEMO = "50564d311000180000000f00170017000900000100000009040001000000000a0000000004000000"

async def main():
    origin, output = sys.argv[1:3]
    assert origin.startswith("https://") and origin.endswith(".chatgpt.site")
    token = sys.stdin.readline().strip()
    assert token
    ctx = ssl.create_default_context(cafile=os.environ.get("CODEX_PROXY_CERT"))
    kwargs = dict(origin=origin, additional_headers={"OAI-Sites-Authorization": "Bearer " + token},
                  ssl=ctx, open_timeout=15, close_timeout=3, max_size=32768, ping_interval=None)
    evidence = []
    async def session(state, ops):
        async with connect("wss://" + origin[8:] + "/admin", **kwargs) as conn:
            commands = [("HELLO", {"resume": state})] + ops
            results = []
            for n, (op, args) in enumerate(commands, 1):
                start = time.monotonic()
                await conn.send(json.dumps(dict(id=n,op=op,**args)))
                r = json.loads(await asyncio.wait_for(conn.recv(), 12))
                assert r.get("ok") is True and r["id"] == n and r["op"] == op, (op, r)
                record = {k:r.get(k) for k in ("op","ok","euid","state","revision","sha256","boot_id","boot_ms","uptime_ms","text","radio")}
                record["rtt_ms"] = round((time.monotonic()-start)*1000,3)
                evidence.append(record)
                results.append(r)
            return results
    results = await session(None,[("PING",{}),("REGISTRY",{"path":"/IDENTITY/euid"}),("RADIO",{}),
                                 ("VM_LOAD",{"hex":DEMO}),("VM_START",{}),("RESTART",{}),("REBOOT",{}),
                                 ("UPDATE",{"slot":"B"})])
    first, ping, registry, radio, load, start, restart, reboot, update = results
    assert first["sha256"] == A and first["revision"] == 1
    assert first["euid"] in registry["text"] and "verified" in radio["text"]
    assert restart["boot_id"] == first["boot_id"] and reboot["boot_id"] != first["boot_id"]
    assert update["sha256"] == B and update["revision"] == 2 and update["state"]["previous"] == "A"
    assert update["boot_id"] != reboot["boot_id"]
    resumed, rolled = await session(update["state"],[("ROLLBACK",{})])
    assert resumed["sha256"] == B and resumed["boot_id"] != update["boot_id"]
    assert rolled["sha256"] == A and rolled["revision"] == 1 and rolled["boot_id"] != resumed["boot_id"]
    assert len({r["euid"] for r in results+[resumed,rolled]}) == 1
    proof = dict(status="PERMANENT_CONTACT_PASS", timestamp_utc=time.strftime("%Y-%m-%dT%H:%M:%SZ",time.gmtime()),
                 transport="Owner-private live WSS", commands=evidence)
    pathlib.Path(output).write_text(json.dumps(proof,indent=2)+"\n")
    print(json.dumps({"status":proof["status"],"commands":len(evidence),"euid":first["euid"],
                      "boot_ids":[r["boot_id"] for r in (first,reboot,update,resumed,rolled)],
                      "rtt_ms":[r["rtt_ms"] for r in evidence]}))

if __name__ == "__main__":
    asyncio.run(main())
