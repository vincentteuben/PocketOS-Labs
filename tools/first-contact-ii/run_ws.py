import asyncio, base64, json, os, pathlib, ssl, sys, time
from websockets.asyncio.client import connect

ROOT=pathlib.Path(__file__).resolve().parent
def b64(b):return base64.b64encode(b).decode()
async def main():
    base=sys.argv[1]
    if not base.startswith("https://") or not base.endswith(".chatgpt.site"):
        raise ValueError("Site origin required")
    token=sys.stdin.readline().strip()
    if not token: raise ValueError("Missing service credential")
    out=pathlib.Path(sys.argv[2])
    ctx=ssl.create_default_context(cafile=os.environ.get("CODEX_PROXY_CERT"))
    node=await asyncio.create_subprocess_exec("node", str(ROOT/"local_peer.cjs"),stdin=asyncio.subprocess.PIPE,stdout=asyncio.subprocess.PIPE)
    async def call(meta,raw):
        assert isinstance(raw,bytes) and 0<len(raw)<=4096
        node.stdin.write((json.dumps({"evidence":meta,"bytes":b64(raw)})+"\n").encode())
        await node.stdin.drain()
        line=await asyncio.wait_for(node.stdout.readline(),10)
        if not line:raise RuntimeError("Local WASM peer failed")
        return json.loads(line)
    try:
        start=time.monotonic()
        async with connect("wss://"+base[8:]+"/contact",additional_headers={"OAI-Sites-Authorization":"Bearer "+token},ssl=ctx,open_timeout=15,close_timeout=3,max_size=8192,ping_interval=None) as conn:
            meta=json.loads(await asyncio.wait_for(conn.recv(),10))
            hello=await asyncio.wait_for(conn.recv(),10)
            boot_ms=(time.monotonic()-start)*1000
            x=await call(meta,hello)
            challenge=base64.b64decode(x["challenge"],validate=True)
            sent=time.monotonic()
            await conn.send(challenge)
            evidence=json.loads(await asyncio.wait_for(conn.recv(),10))
            response=await asyncio.wait_for(conn.recv(),10)
            rtt=(time.monotonic()-sent)*1000
            proof=await call(evidence,response)
            assert proof["status"]=="FIRST_VIRTUAL_CONTACT_II"
            proof["measurements"]={"connect_boot_beacon_ms":boot_ms,"wss_challenge_response_ms":rtt}
            proof["remote_origin"]=base
            out.mkdir(parents=True,exist_ok=True)
            for name,data in {"hello":hello,"challenge":challenge,"response":response}.items():(out/(name+".bin")).write_bytes(data)
            (out/"proof.json").write_text(json.dumps(proof,indent=2)+"\n")
            print(json.dumps(proof,indent=2))
    finally:
        if node.returncode is None:
            node.terminate()
            await node.wait()

if __name__=="__main__":
    try: asyncio.run(main())
    except Exception as e:
        print(type(e).__name__+": "+str(e),file=sys.stderr)
        sys.exit(1)
