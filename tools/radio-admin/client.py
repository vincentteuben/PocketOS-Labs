"""Headless authorized RADIO ADMIN client; actual local PocketOS WASM station.

Use an owner-provisioned Sites service credential on stdin, never argv/files.
The only text on WSS is initial TLS key provisioning. Native Radio bytes
carry authenticated requests and responses. No polling or background work.
"""
import argparse, asyncio, base64, hashlib, json, os, pathlib, secrets, ssl, sys, time
from websockets.asyncio.client import connect
from websockets.exceptions import ConnectionClosed
from urllib.parse import urlsplit

HERE = pathlib.Path(__file__).resolve().parent
A = "8e10688e8394f2d7069e253c9eda7b79291db941b72ab28887020cf0b6710f48"
B = "1bb0a527ca9c0bf5518233e245240ae1a22c73ddc045c2355159f42139ca7802"
DEMO = "50564d311000180000000f00170017000900000100000009040001000000000a0000000004000000"

def checked_origin(value):
    u=urlsplit(value)
    if u.scheme!='https' or not u.hostname or not u.hostname.endswith('.chatgpt.site') or u.netloc!=u.hostname or u.path or u.query or u.fragment:
        raise ValueError('Exact authorized Site origin required')
    return value

def stamp():
    return time.strftime("%Y-%m-%dT%H:%M:%SZ", time.gmtime())

def strict_wire(b):
    assert isinstance(b, bytes) and 0 < len(b) <= 4096, "Native Radio bytes required"
    return b

def describe(b):
    return {"bytes": len(b), "sha256": hashlib.sha256(b).hexdigest()}

def identity():
    while True:
        v=secrets.token_hex(8)
        if v not in ("0"*16,"f"*16):
            return v

class Station:
    def __init__(self, origin, token, controller, resume):
        self.origin, self.token, self.controller, self.resume = origin, token, controller, resume

    async def open(self):
        self.proc = await asyncio.create_subprocess_exec("node", str(HERE/"peer.mjs"),
            stdin=asyncio.subprocess.PIPE, stdout=asyncio.subprocess.PIPE)
        try:
            ctx = ssl.create_default_context(cafile=os.environ.get("CODEX_PROXY_CERT"))
            self.ws = await connect("wss://"+self.origin[8:]+"/radio-admin",origin=self.origin,
                additional_headers={"OAI-Sites-Authorization":"Bearer "+self.token},
                ssl=ctx,open_timeout=15,close_timeout=3,max_size=8192,ping_interval=None)
            await self.ws.send(json.dumps(dict(type="RADIO_HELLO",controller=self.controller,resume=self.resume)))
            self.ready = json.loads(await asyncio.wait_for(self.ws.recv(), 12))
            boot=await self.local({"type":"BOOT","identity":self.controller,"ready":self.ready})
            assert boot.get("ok"), "Local PocketOS boot failed"
            # Never include the ephemeral READY key or session nonce in evidence.
            self.local_boot=boot["boot_id"]
            self.local_digest=boot["sha256"]
            return self
        except BaseException:
            await self.close()
            raise

    async def local(self, value):
        self.proc.stdin.write((json.dumps(value,separators=(",",":"))+"\n").encode())
        await self.proc.stdin.drain()
        line=await asyncio.wait_for(self.proc.stdout.readline(),12)
        assert line,"Local PocketOS process stopped"
        result=json.loads(line)
        if "error" in result:
            raise RuntimeError(result["error"])
        return result

    async def command(self, op, args=None):
        start=time.monotonic()
        sent,received=[],[]
        data=await self.local({"type":"SEND","op":op,"args":args or {}})
        for wire in data["wires"]:
            raw=strict_wire(base64.b64decode(wire,validate=True))
            sent.append(describe(raw))
            await self.ws.send(raw)
        for _ in range(50):
            raw=strict_wire(await asyncio.wait_for(self.ws.recv(),12))
            received.append(describe(raw))
            decoded=await self.local({"type":"RECEIVE","wire":base64.b64encode(raw).decode()})
            if decoded["result"] is not None:
                r=decoded["result"]
                self.resume=r["state"]
                record={k:r.get(k) for k in ("op","ok","euid","state","revision","sha256","boot_id","text","mailbox","controller")}
                record.update(local_boot_id=self.local_boot,TX=sent,RX=received,rtt_ms=round((time.monotonic()-start)*1000,3))
                return record
        raise RuntimeError("Too many native response fragments")

    async def negative(self, kind):
        data=await self.local({"type":"NEGATIVE","kind":kind})
        for wire in data["wires"]:
            await self.ws.send(strict_wire(base64.b64decode(wire,validate=True)))
        try:
            await asyncio.wait_for(self.ws.recv(),12)
        except ConnectionClosed as e:
            assert e.rcvd and e.rcvd.code==1008,"Expected policy rejection of native packet"
            return {"kind":kind,"rejected":True,"close_code":e.rcvd.code}
        raise RuntimeError("Invalid authenticated radio packet accepted")

    async def close(self):
        if hasattr(self,"ws"):
            await self.ws.close()
        if hasattr(self,"proc") and self.proc.returncode is None:
            self.proc.stdin.close()
            try:
                await asyncio.wait_for(self.proc.wait(),3)
            except asyncio.TimeoutError:
                self.proc.terminate()
                await self.proc.wait()

async def acceptance(origin,token):
    controller=identity()
    evidence=[]
    station=await Station(origin,token,controller,None).open()
    try:
        # A long valid PVM package forces request fragmentation; response
        # status/manifest also exercises actual native response fragmentation.
        head=bytearray(16);head[:4]=b"PVM1";head[4:6]=(16).to_bytes(2,"little");head[6:8]=(200).to_bytes(2,"little")
        package=(head+bytearray(200)).hex()
        operations=[("INFO",{}),("PING",{}),("UPTIME",{}),("REGISTRY",{"path":"/IDENTITY/euid"}),
                    ("VM_STATUS",{}),("VM_LOAD",{"hex":package}),("VM_START",{}),("VM_TICK",{}),
                    ("VM_OUTPUT",{}),("RESTART",{}),("VM_STOP",{}),("REBOOT",{}),("PING",{}),
                    ("UPDATE",{"slot":"B"}),("INFO",{}),("ROLLBACK",{}),("PING",{}),("LOG",{})]
        for op,args in operations:
            r=await station.command(op,args)
            assert r["ok"],(op,r["text"])
            evidence.append(r)
        first=evidence[0]; restart=evidence[9]; reboot=evidence[11]; update=evidence[13]; rollback=evidence[15]
        assert first["sha256"]==A and first["revision"]==1 and station.local_digest==A
        assert first["euid"] in evidence[3]["text"]
        assert len(evidence[5]["TX"])>1 and len(first["RX"])>1
        assert restart["boot_id"]==first["boot_id"]
        assert evidence[12]["boot_id"]==reboot["boot_id"]!=first["boot_id"]
        assert update["sha256"]==B and update["revision"]==2 and update["boot_id"]!=reboot["boot_id"]
        assert evidence[14]["boot_id"]==update["boot_id"]
        assert rollback["sha256"]==A and rollback["revision"]==1 and rollback["boot_id"]!=update["boot_id"]
        assert evidence[16]["boot_id"]==rollback["boot_id"]
        assert len({r["euid"] for r in evidence})==1
        assert len({r["mailbox"] for r in evidence})==1 and len({r["local_boot_id"] for r in evidence})==1
        resume=station.resume
    finally:
        await station.close()
    # Real close/reconnect; this is client-carried state, no server database.
    reopened=await Station(origin,token,controller,resume).open()
    try:
        r=await reopened.command("INFO")
        assert r["ok"] and r["euid"]==first["euid"] and r["sha256"]==A and r["boot_id"]!=rollback["boot_id"]
        evidence.append(r)
    finally:
        await reopened.close()
    negative=[]
    for kind in ("forgery","replay"):
        s=await Station(origin,token,identity(),None).open()
        try:
            if kind=="replay":
                assert (await s.command("PING"))["ok"]
            negative.append(await s.negative(kind))
        finally:
            await s.close()
    return dict(status="RADIO_ADMIN_PASS",timestamp_utc=stamp(),transport="owner-private WSS carrying native NEITH Radio bytes",
                test="actual controller / independent native management mailbox / managed guest",commands=evidence,negative=negative)

async def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument("origin")
    parser.add_argument("--acceptance",type=pathlib.Path,help="Run full one-shot acceptance and save public-safe transcript")
    parser.add_argument("--commands",type=pathlib.Path,help="JSON array of command objects, for manual headless use")
    parser.add_argument("--resume-file",type=pathlib.Path,help="Local client-only resume state; contains no credential")
    args=parser.parse_args()
    checked_origin(args.origin)
    assert bool(args.acceptance)!=bool(args.commands), "Choose acceptance or commands"
    token=sys.stdin.readline().strip()
    assert token,"Missing service credential"
    if args.acceptance:
        proof=await acceptance(args.origin,token)
        args.acceptance.write_text(json.dumps(proof,indent=2)+"\n")
        c=proof["commands"]
        print(json.dumps({"status":proof["status"],"commands":len(c),"euid":c[0]["euid"],
            "mailbox":c[0]["mailbox"],"controller":c[0]["controller"],"negative":proof["negative"],
            "tx_frames":sum(len(r["TX"]) for r in c),"rx_frames":sum(len(r["RX"]) for r in c),
            "rtt_ms":[r["rtt_ms"] for r in c]}))
        return
    local=json.loads(args.resume_file.read_text()) if args.resume_file and args.resume_file.exists() else {"controller":identity(),"state":None}
    commands=json.loads(args.commands.read_text())
    assert isinstance(commands,list) and 1<=len(commands)<=64
    station=await Station(args.origin,token,local["controller"],local["state"]).open()
    try:
        for c in commands:
            op=c["op"];r=await station.command(op,{k:v for k,v in c.items() if k!="op"})
            print(json.dumps(r))
            if args.resume_file:
                tmp=args.resume_file.with_suffix(".tmp")
                tmp.write_text(json.dumps({"controller":local["controller"],"state":station.resume})+"\n")
                tmp.replace(args.resume_file)
            if not r["ok"]:
                raise RuntimeError("Native command refused")
    finally:
        await station.close()

if __name__=="__main__":
    if not __debug__:
        raise RuntimeError("Run acceptance without Python optimization")
    asyncio.run(main())
