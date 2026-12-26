//
//  FAST — real WebCrypto, adversarial cases, actual native WASM Radio guests.
//
import assert from 'node:assert/strict';
import {existsSync,readFileSync,mkdtempSync,writeFileSync,rmSync,readdirSync,statSync,chmodSync} from 'node:fs';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
import {spawn} from 'node:child_process';
import {once} from 'node:events';
import readline from 'node:readline';
import {fileURLToPath} from 'node:url';
import {identityPair,identity,ephemeral,sessionKeys,channel,signer,sign,digest,hex,hash,random,REQUEST,RESPONSE} from '../tools/fortress/crypto.mjs';
import {signRelease,verifyRelease} from '../tools/fortress/release.mjs';
import {FortressHost,controllerHandshake,verifyReceipt,validateResult} from '../tools/fortress/endpoint.mjs';
import {Gate,Budget,fortressService,WIRE_BYTES,MAX_IN} from '../tools/fortress/route.mjs';
import {Inbox,tx} from '../tools/radio-admin/protocol.mjs';
import {provision} from '../tools/fortress/provision.mjs';
import {upgrade} from '../tools/permanent-contact/releases.mjs';
const date=Date.now;
Date.now=()=>Math.min(date(),Date.parse('2027-01-30T12:00:00Z'));

const [server,controller,release,foreign]=await Promise.all(Array.from({length:4},()=>identityPair()));
const s=await identity(server.publicKey,server.privateKey),c=await identity(controller.publicKey,controller.privateKey);
assert.notEqual(s.euid,c.euid);assert.equal((await identity(server.publicKey)).euid,s.euid);
await assert.rejects(identity(server.publicKey,foreign.privateKey),/Signature/);

// Standard WebCrypto ECDH/HKDF/AES-GCM, using independent ephemeral keypairs.
const ea=await ephemeral(),eb=await ephemeral(),transcript=hex(random(32));
const ka=await sessionKeys(ea.privateKey,eb.publicKey,transcript),kb=await sessionKeys(eb.privateKey,ea.publicKey,transcript);
const context={transcript,source:c.euid,destination:s.euid,direction:REQUEST};
const sender=channel({...context,key:ka.request}),recipient=channel({...context,key:kb.request});
const request={id:1,op:'TODO_ADD',title:'private maintenance'};
const [frame]=await sender.seal(1,request);
assert.ok(frame.length<=224);assert.ok(!Buffer.from(frame).includes(Buffer.from(request.title)));
assert.deepEqual((await new Inbox(recipient).push(frame)).value,request);
await assert.rejects(sender.seal(1,request),/sequence/);
const replay=new Inbox(recipient);await replay.push(frame);await assert.rejects(replay.push(frame),/Replay/);
const modified=frame.slice();modified[20]^=1;await assert.rejects(new Inbox(recipient).push(modified));
// Exhaustive single-bit mutation of one complete encrypted command frame.
let mutations=0;
for(let i=0;i<frame.length;i++)for(let bit=0;bit<8;bit++) {
    const bad=frame.slice();bad[i]^=1<<bit;
    await assert.rejects(new Inbox(recipient).push(bad));mutations++;
}
for(const size of [0,1,12,27,225,4096])await assert.rejects(new Inbox(recipient).push(new Uint8Array(size)));
console.log('PASS FORTRESS '+mutations+' single-bit wire mutations and 6 malformed lengths rejected');
for(const cfg of [{source:s.euid,destination:c.euid},{transcript:hex(random(32))},{direction:RESPONSE},{key:kb.response}])
    await assert.rejects(new Inbox(channel({...context,key:kb.request,...cfg})).push(frame));
const large={id:2,op:'VM_LOAD',hex:'aa'.repeat(768)};
const frames=await sender.seal(2,large);assert.ok(frames.length>1);
await assert.rejects(replay.push(frames[1]),/Out-of-order/);
const ordered=new Inbox(recipient);await ordered.push(frame);
let decoded;for(const f of frames)decoded=await ordered.push(f);
assert.deepEqual(decoded.value,large);
await assert.rejects(sender.seal(3,{oversized:'x'.repeat(9000)}),/limit/);
await assert.rejects(sender.seal(3,{id:3,op:'PING'}),/sequence/);

// Signed release verification must detect both valid-but-unapproved old pins
// and actual binary tampering. Tiny valid modules permit schema-only FAST.
const path=new URL('../build/runtime/PocketOS.wasm',import.meta.url),native=existsSync(path);
const a=native?readFileSync(path):Uint8Array.from([0,97,115,109,1,0,0,0]);
const b=native?upgrade(a):Uint8Array.from([...a,0,2,1,65]);
const binaries={A:a,B:b},releaseKey=await signer(release.privateKey);
const signedRelease=await signRelease(binaries,releaseKey);
const releaseDigest=await digest(signedRelease.manifest);
const config={serverPublic:server.publicKey,controllerPublic:controller.publicKey,releasePublic:release.publicKey,releaseDigest,signedRelease};
assert.equal((await verifyRelease(signedRelease,release.publicKey,releaseDigest,binaries)).release,releaseDigest);
const tampered=Uint8Array.from(b);tampered[tampered.length-1]^=1;
await assert.rejects(verifyRelease(signedRelease,release.publicKey,releaseDigest,{A:a,B:tampered}),/hash/);
await assert.rejects(verifyRelease(signedRelease,foreign.publicKey,releaseDigest),/Signature/);
await assert.rejects(verifyRelease(signedRelease,release.publicKey,'0'.repeat(64)),/Unapproved/);
const wrongManifest=structuredClone(signedRelease);wrongManifest.manifest.slots.B.bytes++;
await assert.rejects(verifyRelease(wrongManifest,release.publicKey,await digest(wrongManifest.manifest)),/Signature/);
const invalidCore=structuredClone(signedRelease.manifest);invalidCore.core='0'.repeat(40);
await assert.rejects(verifyRelease({manifest:invalidCore,signature:await sign(releaseKey,'release',invalidCore)},
    release.publicKey,await digest(invalidCore)),/pin mismatch/);

let now=0;const gate=new Gate(()=>now);
for(let i=0;i<6;i++){assert.ok(gate.acquire());assert.equal(gate.acquire(),false);gate.release();}
assert.equal(gate.acquire(),false);now=60000;assert.ok(gate.acquire());gate.release();
const budget=new Budget();
assert.throws(()=>budget.take('bad',1));assert.throws(()=>budget.take('in',WIRE_BYTES+1));
for(let n=0;n<MAX_IN;n+=WIRE_BYTES)budget.take('in',WIRE_BYTES);
assert.throws(()=>budget.take('in',1),/budget/);
const router=fortressService({},config);
for(const pathname of ['/','/admin','/radio-admin'])assert.equal((await router.fetch(new Request('https://private.example'+pathname))).status,404);
assert.equal((await router.fetch(new Request('https://private.example/fortress',{headers:{upgrade:'websocket',origin:'https://foreign.example'}}))).status,403);
assert.equal((await router.fetch(new Request('https://private.example/fortress',{method:'POST'}))).status,404);
console.log('PASS FORTRESS crypto, nonce/sequence, encrypted fragmentation, wrong key/direction, signed release/hash/pin, rate/byte bounds and no legacy route');

const modules={A:new WebAssembly.Module(a),B:new WebAssembly.Module(b)};
await assert.rejects(FortressHost.create(modules,config,foreign.privateKey),/Signature/);
await assert.rejects(FortressHost.create(modules,{...config,controllerPublic:server.publicKey},server.privateKey),/roles/);
const host=await FortressHost.create(modules,config,server.privateKey);
const firstChallenge=await host.begin();
const changed=structuredClone(firstChallenge.challenge);changed.body.nonce=hex(random(32));
await assert.rejects(controllerHandshake(config,controller.privateKey,changed),/Signature/);
await assert.rejects(controllerHandshake(config,foreign.privateKey,firstChallenge.challenge),/Signature/);
const firstProof=await controllerHandshake(config,controller.privateKey,firstChallenge.challenge);
const otherChallenge=await host.begin();
await assert.rejects(otherChallenge.accept(firstProof.proof),/Wrong handshake/);
await assert.rejects(otherChallenge.accept(firstProof.proof),/consumed/);
const delayed=await host.begin(),delayedProof=await controllerHandshake(config,controller.privateKey,delayed.challenge);
const clock=Date.now;const later=clock()+11000;Date.now=()=>later;
await assert.rejects(delayed.accept(delayedProof.proof),/expired/);Date.now=clock;
console.log('PASS FORTRESS pinned mutual identity; forged challenge, wrong controller, old proof and expired challenge rejected before native boot');
if(!native){console.log('SKIP FORTRESS native acceptance (build runtime first)');process.exit(0);}

async function open() {
    const {challenge,accept}=await host.begin();
    const local=await controllerHandshake(config,controller.privateKey,challenge);
    const remote=await accept(local.proof);
    return {client:await local.finish(remote.ready,modules.A),endpoint:remote.endpoint};
}
const readyChallenge=await host.begin();
const readyClient=await controllerHandshake(config,controller.privateKey,readyChallenge.challenge);
const readyServer=await readyChallenge.accept(readyClient.proof);
const wrongReady=structuredClone(readyServer.ready);wrongReady.body.transcript='0'.repeat(64);
await assert.rejects(readyClient.finish(wrongReady,modules.A),/Signature/);
const {client,endpoint}=await open();
const records=[];
async function command(session,op,args={}) {
    let result=null,wireCount=0;
    const id=session.client.seq+1;
    for(const wire of await session.client.send(op,args)) {
        wireCount++;
        for(const returned of await session.endpoint.transfer(wire)) {
            wireCount++;
            const received=await session.client.receive(returned);
            if(received){assert.equal(result,null);result=received;}
        }
    }
    assert.ok(result&&result.result.ok,JSON.stringify(result));
    return {record:{request:{id,op,...args},...result},wireCount};
}
// Capture a genuine encrypted native application packet for replay testing.
let oldPayload;
const originalSeal=client.outgoing.seal.bind(client.outgoing);
client.outgoing.seal=async (...args)=>{const f=await originalSeal(...args);if(!oldPayload)oldPayload=f[0].slice();return f;};
const initial=(await command({client,endpoint},'INFO')).record;records.push(initial);
assert.equal(initial.result.state.euid,s.euid);
assert.equal(initial.result.sha256,await hash(a));
for(const [op,args] of [['TODO_ADD',{title:'Check power'}],['TODO_LIST',{}],['PING',{}],['REBOOT',{}],
    ['TODO_LIST',{}],['UPDATE',{slot:'B'}],['ROLLBACK',{}],['LOG',{}]]) {
    const r=await command({client,endpoint},op,args);records.push(r.record);
}
assert.equal(records[2].result.todo.items[0].title,'Check power');
assert.notEqual(records[4].result.boot_id,initial.result.boot_id);
assert.deepEqual(records[5].result.todo.items,[]);
assert.equal(records[6].result.revision,2);assert.equal(records[7].result.revision,1);
for(const r of records)assert.equal(r.result.state.euid,s.euid);
let head='0'.repeat(64);
const publicIdentity=await identity(server.publicKey);
for(const r of records)head=await verifyReceipt(publicIdentity,r.audit,client.transcript,releaseDigest,head,r.request.id,r.request,r.result);
assert.equal(head,client.head);assert.equal(head,endpoint.head);
const last=records.at(-1),changedResult=structuredClone(last.result);changedResult.text='tampered';
assert.throws(()=>validateResult({...last.result,sha256:'0'.repeat(64)},last.request,publicIdentity,signedRelease.manifest.slots),/Unapproved/);
const modifiedReceipt=structuredClone(last.audit);modifiedReceipt.signature=(modifiedReceipt.signature[0]==='0'?'1':'0')+modifiedReceipt.signature.slice(1);
await assert.rejects(verifyReceipt(publicIdentity,modifiedReceipt,client.transcript,releaseDigest,records.at(-2).audit.head,last.request.id,last.request,last.result),/Signature/);
await assert.rejects(verifyReceipt(publicIdentity,last.audit,client.transcript,releaseDigest,records.at(-2).audit.head,last.request.id,last.request,changedResult),/chain/);

// Same-session application replay in a fresh native Radio frame after reboot.
const before=endpoint.target.count;
await assert.rejects(endpoint.transfer(tx(client.guest,client.mailbox,oldPayload)),/Replay/);
assert.equal(endpoint.target.count,before);assert.equal(endpoint.failed,true);
await assert.rejects(endpoint.transfer(tx(client.guest,client.mailbox,oldPayload)),/Closed/);
// Cross-session replay in a new native Radio frame at sequence 1.
const reopened=await open();
assert.notEqual(reopened.client.transcript,client.transcript);
assert.equal(reopened.endpoint.target.state.euid,s.euid);
assert.notEqual(reopened.endpoint.target.guest.bootId,initial.result.boot_id);
await assert.rejects(reopened.endpoint.transfer(tx(reopened.client.guest,reopened.client.mailbox,oldPayload)));
assert.equal(reopened.endpoint.target.count,0);
const forged=await open();
let bad;
const seal=forged.client.outgoing.seal.bind(forged.client.outgoing);
forged.client.outgoing.seal=async(...args)=>{const f=await seal(...args);bad=f[0].slice();return f;};
await forged.client.send('TODO_ADD',{title:'Never execute'});bad[20]^=1;
await assert.rejects(forged.endpoint.transfer(tx(forged.client.guest,forged.client.mailbox,bad)));
assert.equal(forged.endpoint.target.count,0);

// Exercise the actual Worker route with an in-memory WebSocketPair shim.
// This checks route state, not a hosted Cloudflare deployment.
const originalPair=globalThis.WebSocketPair,originalResponse=globalThis.Response;
class MockSocket {
    constructor(){this.listeners={};this.messages=[];this.waiters=[];this.closed=false;}
    accept(){}
    addEventListener(type,fn){(this.listeners[type]??=[]).push(fn);}
    emit(type,event){for(const f of this.listeners[type]??[])f(event);}
    send(data){assert.ok(!this.closed);queueMicrotask(()=>{
        if(this.peer.closed)return;
        if(this.peer.listeners.message?.length)this.peer.emit('message',{data});
        else if(this.peer.waiters.length)this.peer.waiters.shift()(data);
        else this.peer.messages.push(data);
    });}
    receive(){
        if(this.messages.length)return Promise.resolve(this.messages.shift());
        return new Promise((resolve,reject)=>{
            const timeout=setTimeout(()=>reject(Error('Mock WSS timeout')),1000);
            this.waiters.push(data=>{clearTimeout(timeout);resolve(data);});
        });
    }
    close(code=1000){if(this.closed)return;this.closed=this.peer.closed=true;this.code=this.peer.code=code;this.emit('close',{});this.peer.emit('close',{});}
}
globalThis.WebSocketPair=class {constructor(){this[0]=new MockSocket();this[1]=new MockSocket();this[0].peer=this[1];this[1].peer=this[0];}};
globalThis.Response=class {constructor(body,options){
    if(options.status===101){this.status=101;this.webSocket=options.webSocket;}
    else return new originalResponse(body,options);
}};
const route=fortressService(modules,config),upgradeRequest=()=>new Request('https://private.example/fortress',
    {headers:{upgrade:'websocket',origin:'https://private.example'}});
let ws;
try {
    assert.equal((await route.fetch(upgradeRequest(),{})).status,503);
    const response=await route.fetch(upgradeRequest(),{FORTRESS_IDENTITY_PKCS8:server.privateKey});
    assert.equal(response.status,101);ws=response.webSocket;
    assert.equal((await route.fetch(upgradeRequest(),{FORTRESS_IDENTITY_PKCS8:server.privateKey})).status,429);
    const local=await controllerHandshake(config,controller.privateKey,JSON.parse(await ws.receive()));
    ws.send(JSON.stringify(local.proof));
    const cli=await local.finish(JSON.parse(await ws.receive()),modules.A);
    for(const wire of await cli.send('INFO'))ws.send(wire);
    let responseBody;
    for(let i=0;i<42&&!responseBody;i++)responseBody=await cli.receive(await ws.receive());
    assert.equal(responseBody.result.state.euid,s.euid);
    // A plaintext JSON command cannot bypass the sealed channel.
    ws.send(JSON.stringify({id:2,op:'REBOOT'}));
    for(let i=0;i<100&&!ws.closed;i++)await new Promise(r=>setTimeout(r,1));
    assert.equal(ws.code,1008);
    assert.equal((await route.fetch(upgradeRequest(),{})).status,503);
    const next=await route.fetch(upgradeRequest(),{FORTRESS_IDENTITY_PKCS8:server.privateKey});
    assert.equal(next.status,101);next.webSocket.close();
} finally {
    ws?.close();
    if(originalPair===undefined)delete globalThis.WebSocketPair;else globalThis.WebSocketPair=originalPair;
    globalThis.Response=originalResponse;
}
console.log('PASS FORTRESS Worker route shim: signed handshake, native ciphertext, no concurrent sessions, plaintext rejected and session released');

// Real offline package and audit verifier. No production key or deployment generated.
const tmp=mkdtempSync(join(tmpdir(),'pocketos-fortress-'));
try {
    for(const [name,value] of [['A.wasm',a],['B.wasm',b],['server.pub',server.publicKey],['controller.pub',controller.publicKey],
        ['release.pub',release.publicKey],['signed.json',JSON.stringify(signedRelease)],['config.json',JSON.stringify(config)]])
        writeFileSync(join(tmp,name),value);
    const p=name=>join(tmp,name);
    const generated=await provision(['keygen',p('offline-generated')]);
    assert.equal((statSync(p('offline-generated.key')).mode&0o077),0);
    assert.ok(generated.publicKey);await assert.rejects(provision(['keygen',p('offline-generated')]));
    writeFileSync(p('release.key'),release.privateKey,{mode:0o600});
    const sig=await provision(['sign',p('A.wasm'),p('B.wasm'),p('release.key'),p('signed-again.json')]);
    assert.equal(sig.releaseDigest,releaseDigest);
    chmodSync(p('release.key'),0o644);
    await assert.rejects(provision(['sign',p('A.wasm'),p('B.wasm'),p('release.key'),p('bad-signed.json')]),/owner-only/);
    const pack=await provision(['pack',p('A.wasm'),p('B.wasm'),p('signed.json'),releaseDigest,p('server.pub'),p('controller.pub'),p('release.pub'),p('bundle')]);
    assert.equal(pack.target,s.euid);
    assert.equal(await hash(readFileSync(p('bundle/A.wasm'))),signedRelease.manifest.slots.A.sha256);
    assert.ok(!readdirSync(p('bundle')).some(n=>n.endsWith('.key')));
    for(const key of [server.privateKey,controller.privateKey,release.privateKey])
       assert.ok(!readFileSync(p('bundle/config.json'),'utf8').includes(key));
    writeFileSync(p('audit.jsonl'),records.map(r=>JSON.stringify(r)).join('\n')+'\n');
    assert.equal((await provision(['audit-verify',p('config.json'),p('audit.jsonl'),head])).verified,records.length);
    writeFileSync(p('truncated.jsonl'),records.slice(0,-1).map(r=>JSON.stringify(r)).join('\n')+'\n');
    await assert.rejects(provision(['audit-verify',p('config.json'),p('truncated.jsonl'),head]),/checkpoint/);
    writeFileSync(p('bad.wasm'),tampered);
    await assert.rejects(provision(['pack',p('A.wasm'),p('bad.wasm'),p('signed.json'),releaseDigest,p('server.pub'),p('controller.pub'),p('release.pub'),p('bad-bundle')]),/hash/);
    assert.ok(!existsSync(p('bad-bundle')));
    // Exercise the real packaged headless peer subprocess, not a mock controller.
    writeFileSync(p('controller.key'),controller.privateKey,{mode:0o600});
    const proc=spawn(process.execPath,[fileURLToPath(new URL('../tools/fortress/peer.mjs',import.meta.url)),p('bundle'),p('controller.key')],{stdio:['pipe','pipe','inherit']});
    const ended=once(proc,'exit'),lines=readline.createInterface({input:proc.stdout})[Symbol.asyncIterator]();
    const local=async value=>{
        proc.stdin.write(JSON.stringify(value)+'\n');
        let timer;try{
            const line=await Promise.race([lines.next(),new Promise((_,reject)=>{timer=setTimeout(()=>reject(Error('Peer timed out')),3000);})]);
            assert.equal(line.done,false);const r=JSON.parse(line.value);assert.ok(!r.error);return r;
        }finally{clearTimeout(timer);}
    };
    try {
        const {challenge,accept}=await host.begin();
        const response=await local({type:'CHALLENGE',challenge});
        const {endpoint:remote,ready}=await accept(response.proof);
        assert.ok((await local({type:'READY',ready})).ok);
        const sent=await local({type:'SEND',op:'INFO'});
        let received=null;
        for(const wire of sent.wires)for(const reply of await remote.transfer(new Uint8Array(Buffer.from(wire,'base64')))){
            const r=await local({type:'RECEIVE',wire:Buffer.from(reply).toString('base64')});if(r.received)received=r.received;
        }
        assert.equal(received.result.state.euid,s.euid);
        assert.ok(received.audit.signature);
    }finally{proc.stdin.end();const [code]=await ended;assert.equal(code,0);}

} finally {rmSync(tmp,{recursive:true,force:true});}
console.log('PASS FORTRESS real native NEITH: encrypted TODO/PING, reboot/A-B/rollback, stable derived identity, signed receipt chain, tampered binary, same-session and cross-session replay, forged native ciphertext, verified offline packaging');
