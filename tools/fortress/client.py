"""Fortress headless WSS transport: no server deployment, no key on the wire.

The public package and controller.key belong to the local trusted station.
Supply the existing private Site bearer credential on stdin, never argv.
"""
import argparse, asyncio, base64, json, os, pathlib, ssl, sys
from urllib.parse import urlsplit
from websockets.asyncio.client import connect

HERE = pathlib.Path(__file__).resolve().parent

def require(test, message):
    if not test:
        raise ValueError(message)

async def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("origin")
    parser.add_argument("package", type=pathlib.Path)
    parser.add_argument("controller_key", type=pathlib.Path)
    parser.add_argument("commands", type=pathlib.Path)
    parser.add_argument("audit", type=pathlib.Path)
    args = parser.parse_args()
    u = urlsplit(args.origin)
    require(u.scheme == "https" and u.hostname and u.hostname.endswith(".chatgpt.site")
            and u.netloc == u.hostname and not (u.path or u.query or u.fragment), "Exact private Site origin required")
    require(args.commands.stat().st_size <= 65536, "Command file too large")
    commands = json.loads(args.commands.read_text())
    require(isinstance(commands, list) and 1 <= len(commands) <= 64
            and all(isinstance(c, dict) and isinstance(c.get("op"), str) and "id" not in c for c in commands), "Invalid command list")
    token = sys.stdin.readline().strip()
    require(bool(token), "Missing authorized Sites credential")
    proc = await asyncio.create_subprocess_exec("node", str(HERE / "peer.mjs"), str(args.package), str(args.controller_key),
                                               stdin=asyncio.subprocess.PIPE, stdout=asyncio.subprocess.PIPE)
    async def local(message):
        proc.stdin.write((json.dumps(message, separators=(",", ":")) + "\n").encode())
        await proc.stdin.drain()
        line = await asyncio.wait_for(proc.stdout.readline(), 12)
        require(bool(line), "Local Fortress controller stopped")
        result = json.loads(line)
        require("error" not in result, "Local Fortress rejected message")
        return result
    async def text(ws):
        message = await asyncio.wait_for(ws.recv(), 12)
        require(isinstance(message, str) and len(message) <= 4096, "Invalid handshake")
        return json.loads(message)
    try:
        ctx = ssl.create_default_context(cafile=os.environ.get("CODEX_PROXY_CERT"))
        fd = os.open(args.audit, os.O_CREAT | os.O_EXCL | os.O_WRONLY, 0o600)
        with os.fdopen(fd, "w") as audit:
            async with connect("wss://" + args.origin[8:] + "/fortress", origin=args.origin,
                               additional_headers={"OAI-Sites-Authorization": "Bearer " + token},
                               ssl=ctx, open_timeout=10, close_timeout=3, max_size=4096, ping_interval=None) as ws:
                challenge = await text(ws)
                await ws.send(json.dumps((await local({"type":"CHALLENGE","challenge":challenge}))["proof"]))
                require((await local({"type":"READY","ready":await text(ws)}))["ok"], "Identity confirmation failed")
                for i, command in enumerate(commands, 1):
                    op = command["op"]
                    q = await local({"type":"SEND","op":op,"args":{k:v for k,v in command.items() if k != "op"}})
                    for w in q["wires"]:
                        wire = base64.b64decode(w, validate=True)
                        require(1 <= len(wire) <= 4096, "Radio wire limit")
                        await ws.send(wire)
                    for _ in range(50):
                        wire = await asyncio.wait_for(ws.recv(), 12)
                        require(isinstance(wire, bytes) and 1 <= len(wire) <= 4096, "Expected native Radio ciphertext")
                        answer = (await local({"type":"RECEIVE","wire":base64.b64encode(wire).decode()}))["received"]
                        if answer is not None:
                            record = {"request":{"id":i,**command},**answer}
                            audit.write(json.dumps(record,separators=(",",":"))+"\n")
                            audit.flush()
                            os.fsync(audit.fileno())
                            print(json.dumps({"result":answer["result"],"head":answer["audit"]["head"]}))
                            require(answer["result"]["ok"], "Remote operation refused")
                            break
                    else:
                        raise ValueError("Missing authenticated response")
    finally:
        if proc.returncode is None:
            proc.stdin.close()
            try:
                await asyncio.wait_for(proc.wait(), 3)
            except asyncio.TimeoutError:
                proc.terminate()
                await proc.wait()

if __name__ == "__main__":
    asyncio.run(main())
