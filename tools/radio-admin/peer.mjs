// =============================================================================
// Headless local PocketOS station. JSON-lines control pipe is LOCAL ONLY.
// WSS transport moves the native Radio bytes; command results are returned
// only after native unicast RX and HMAC verification, not host JSON.
// =============================================================================
import readline from 'node:readline';
import {readFileSync} from 'node:fs';
import {createHash} from 'node:crypto';
import {controller} from './endpoint.mjs';
import {channel,REQUEST,hex,random,tx,check} from './protocol.mjs';
const binary=readFileSync(process.env.POCKETOS_WASM||new URL('../../build/runtime/PocketOS.wasm',import.meta.url));
const digest=createHash('sha256').update(binary).digest('hex');
const module=new WebAssembly.Module(binary),manifest={revision:1,sha256:digest,bytes:binary.length};
let peer,ready;
const wireOut=a=>a.map(b=>Buffer.from(b).toString('base64'));
for await(const line of readline.createInterface({input:process.stdin,crlfDelay:Infinity})) {
    try {
        check(line.length<=32768,'Pipe input too large');
        const q=JSON.parse(line);
        let result;
        if(q.type==='BOOT') {
            check(!peer,'Already booted');
            ready=q.ready;peer=await controller(module,manifest,q.identity,ready);
            result={ok:true,identity:q.identity,sha256:digest,boot_id:peer.guest.bootId};
        } else if(q.type==='SEND') {
            result={wires:wireOut(await peer.send(q.op,q.args||{}))};
        } else if(q.type==='RECEIVE') {
            const b=Buffer.from(q.wire,'base64'),r=await peer.receive(new Uint8Array(b));
            result={result:r};
        } else if(q.type==='NEGATIVE') {
            // Acceptance-only: create a real native packet with a wrong key
            // or replay a previously accepted authenticated application seq.
            check(q.kind==='forgery'||q.kind==='replay','Unknown negative test');
            const auth=await channel({key:q.kind==='forgery'?hex(random(32)):ready.key,session:ready.session,
                source:ready.controller,destination:ready.mailbox,direction:REQUEST});
            const request=q.kind==='forgery'?{id:1,op:'UPDATE',slot:'B'}:{id:1,op:'PING'};
            const frames=await auth.seal(1,request);
            result={wires:wireOut(frames.map(f=>tx(peer.guest,ready.mailbox,f)))};
        } else throw Error('Unsupported local command');
        console.log(JSON.stringify(result));
    } catch(e) {console.log(JSON.stringify({error:String(e.message).slice(0,200)}));process.exitCode=1;break;}
}
