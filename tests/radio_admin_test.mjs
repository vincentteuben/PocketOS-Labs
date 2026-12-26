import assert from 'node:assert/strict';
import {existsSync,readFileSync} from 'node:fs';
import {channel,Inbox,REQUEST,RESPONSE,hex,random,newId,tx,rx,unhex} from '../tools/radio-admin/protocol.mjs';
import {Endpoint,bootstrap,controller} from '../tools/radio-admin/endpoint.mjs';
import {Guest,DEMO,parse} from '../tools/permanent-contact/supervisor.mjs';
import {service} from '../tools/permanent-contact/service.mjs';
import {upgrade,sha} from '../tools/permanent-contact/releases.mjs';
const wallClock=Date.now;
Date.now=()=>Math.min(wallClock(),Date.parse('2027-01-30T12:00:00Z'));

const src=newId(),dst=newId(),conf={key:hex(random(32)),session:hex(random(16))};
const auth=await channel({...conf,source:src,destination:dst,direction:REQUEST});
const req={id:1,op:'UPDATE',slot:'B'};
const [frame]=await auth.seal(1,req);
let inbox=new Inbox(auth);
assert.deepEqual((await inbox.push(frame)).value,req);
await assert.rejects(inbox.push(frame),/Replay/);
const corrupt=frame.slice();corrupt[28]^=1;
await assert.rejects(new Inbox(auth).push(corrupt),/HMAC/);
for(const cfg of [{key:hex(random(32))},{session:hex(random(16))},{direction:RESPONSE},{source:newId()},{destination:newId()}]) {
    const other=await channel({...conf,source:src,destination:dst,direction:REQUEST,...cfg});
    await assert.rejects(new Inbox(other).push(frame));
}
const large={id:1,op:'VM_LOAD',hex:'aa'.repeat(768)};
const chunks=await auth.seal(1,large);
assert.ok(chunks.length>1);
await assert.rejects(new Inbox(auth).push(chunks[1]),/Out-of-order/);
inbox=new Inbox(auth);assert.equal(await inbox.push(chunks[0]),null);
await assert.rejects(inbox.push(chunks[0]),/duplicate/);
inbox=new Inbox(auth);
let result;for(const c of chunks)result=await inbox.push(c);
assert.deepEqual(result.value,large);
await assert.rejects(auth.seal(1,{text:'x'.repeat(9000)}));
assert.throws(()=>bootstrap(JSON.stringify({type:'RADIO_HELLO',controller:src,resume:null,key:'chosen by client'})));
assert.throws(()=>bootstrap(JSON.stringify({type:'RADIO_HELLO',controller:'bad',resume:null})));
for(const r of [{id:1,op:'TODO_ADD',title:'x'.repeat(25)},{id:1,op:'TODO_ADD',title:'x\n'},
    {id:1,op:'TODO_SET',task:1,state:'INVALID'},{id:1,op:'TODO_REMOVE',task:0},
    {id:1,op:'TODO_LIST',shell:'whoami'}])assert.throws(()=>parse(JSON.stringify(r)));
assert.equal(parse(JSON.stringify({id:1,op:'TODO_ADD',title:'Check power'})).title,'Check power');
const router=service({}, {},'page');
assert.equal((await router.fetch(new Request('https://private.example/radio-admin',{headers:{upgrade:'websocket',origin:'https://evil.example'}}))).status,403);
assert.equal((await router.fetch(new Request('https://private.example/radio-admin',{method:'POST'}))).status,404);
console.log('PASS RADIO ADMIN HMAC, source/destination, session/direction, forged tag, replay, fragment order/size, bootstrap, origin and method');

const path=new URL('../build/runtime/PocketOS.wasm',import.meta.url);
if(!existsSync(path)){console.log('SKIP RADIO ADMIN native lifecycle (build runtime first)');process.exit(0);}
const a=readFileSync(path),b=upgrade(a),mods={A:new WebAssembly.Module(a),B:new WebAssembly.Module(b)};
const manifest={A:{revision:1,sha256:sha(a),bytes:a.length},B:{revision:2,sha256:sha(b),bytes:b.length}};
const open=async(resume=null)=>{
    const identity=newId();
    const {endpoint,ready}=await Endpoint.open(mods,manifest,bootstrap(JSON.stringify({type:'RADIO_HELLO',controller:identity,resume})));
    const client=await controller(mods.A,manifest.A,identity,ready);
    return {endpoint,ready,client};
};
const session=await open(),{endpoint,client,ready}=session;
async function execute(s,op,args={}) {
    let answer=null,txCount=0,rxCount=0;
    for(const wire of await s.client.send(op,args)) {
        txCount++;
        for(const returned of await s.endpoint.transfer(wire)) {
            rxCount++;
            const received=await s.client.receive(returned);
            if(received){assert.equal(answer,null);answer=received;}
        }
    }
    assert.ok(answer,'No authenticated NEITH response');
    return {...answer,txCount,rxCount};
}
const first=await execute(session,'INFO');
assert.ok(first.ok&&first.revision===1&&first.state.euid===ready.target);
assert.equal(first.mailbox,ready.mailbox);assert.notEqual(first.mailbox,first.state.euid);
assert.ok(first.rxCount>1,'Expected real response fragmentation');
assert.ok((await execute(session,'PING')).ok);
assert.match((await execute(session,'REGISTRY',{path:'/IDENTITY/euid'})).text,new RegExp(first.euid));
assert.ok((await execute(session,'VM_LOAD',{hex:DEMO})).ok);
assert.ok((await execute(session,'VM_START')).ok);
assert.ok((await execute(session,'VM_TICK')).ok);
const restart=await execute(session,'RESTART');assert.ok(restart.ok);assert.equal(restart.boot_id,first.boot_id);
const memory=endpoint.target.guest.w.memory,mailboxMemory=endpoint.mailbox.w.memory,controllerMemory=client.guest.w.memory;
const added=await execute(session,'TODO_ADD',{title:'Check radio'});
assert.equal(added.todo.id,1);
assert.deepEqual((await execute(session,'TODO_LIST')).todo.items,[{id:1,state:'PENDING',title:'Check radio'}]);
assert.ok((await execute(session,'TODO_SET',{task:1,state:'DONE'})).ok);
assert.deepEqual((await execute(session,'TODO_LIST')).todo.items,[{id:1,state:'DONE',title:'Check radio'}]);
assert.ok((await execute(session,'TODO_REMOVE',{task:1})).ok);
assert.deepEqual((await execute(session,'TODO_LIST')).todo.items,[]);
assert.ok((await execute(session,'TODO_ADD',{title:'Volatile task'})).ok);
const reboot=await execute(session,'REBOOT');assert.ok(reboot.ok&&reboot.boot_id!==first.boot_id);assert.notEqual(endpoint.target.guest.w.memory,memory);
assert.deepEqual((await execute(session,'TODO_LIST')).todo.items,[]);
assert.ok((await execute(session,'PING')).ok);
const updated=await execute(session,'UPDATE',{slot:'B'});assert.ok(updated.ok&&updated.revision===2&&updated.sha256===manifest.B.sha256);
assert.equal(endpoint.target.guest.w.pc_revision(),2);assert.notEqual(updated.boot_id,reboot.boot_id);
assert.ok((await execute(session,'PING')).ok);
const rolled=await execute(session,'ROLLBACK');assert.ok(rolled.ok&&rolled.revision===1&&rolled.sha256===manifest.A.sha256);
assert.notEqual(rolled.boot_id,updated.boot_id);
assert.equal(endpoint.mailbox.w.memory,mailboxMemory);assert.equal(client.guest.w.memory,controllerMemory);
for(const r of [reboot,updated,rolled])assert.equal(r.euid,first.euid);
assert.ok((await execute(session,'PING')).ok);
// A PVM load long enough to cross several native packets, and native execution.
const h=Buffer.alloc(16);h.write('PVM1');h.writeUInt16LE(16,4);h.writeUInt16LE(200,6);
const long=Buffer.concat([h,Buffer.alloc(200)]).toString('hex');
const lr=await execute(session,'VM_LOAD',{hex:long});assert.ok(lr.ok,lr.text);assert.ok(lr.txCount>1);
assert.ok((await execute(session,'VM_START')).ok);assert.ok((await execute(session,'LOG')).ok);

// Native frame CRC is valid: re-signing a corrupted application payload is NOT allowed.
// The peer re-encodes a tampered envelope in a *fresh* NEITH frame, so the HMAC
// rejection is verified at application boundary, not merely by transport CRC.
const attacked=await open();
const badAuth=await channel({key:attacked.ready.key,session:attacked.ready.session,source:attacked.ready.controller,destination:attacked.ready.mailbox,direction:REQUEST});
const [signed]=await badAuth.seal(1,{id:1,op:'UPDATE',slot:'B'});
const modified=signed.slice();modified[28]^=1;
const before=attacked.endpoint.target.status();
await assert.rejects(attacked.endpoint.transfer(tx(attacked.client.guest,attacked.ready.mailbox,modified)),/HMAC/);
assert.equal(attacked.endpoint.target.count,0);assert.equal(attacked.endpoint.target.status().boot_id,before.boot_id);
const legit=await attacked.endpoint.transfer(tx(attacked.client.guest,attacked.ready.mailbox,signed));
assert.ok(legit.length>1);assert.equal(attacked.endpoint.target.state.active,'B');
const after=attacked.endpoint.target.status();
await assert.rejects(attacked.endpoint.transfer(tx(attacked.client.guest,attacked.ready.mailbox,signed)),/Replay/);
assert.equal(attacked.endpoint.target.count,1);assert.equal(attacked.endpoint.target.status().boot_id,after.boot_id);

// Send a valid HMAC packet from a different native EUID: rejected before dispatch.
const spoof=await open(),foreign=new Guest(mods.A,manifest.A,newId());
const sig=await channel({key:spoof.ready.key,session:spoof.ready.session,source:spoof.ready.controller,destination:spoof.ready.mailbox,direction:REQUEST});
const [wrongSender]=await sig.seal(1,{id:1,op:'REBOOT'});
await assert.rejects(spoof.endpoint.transfer(tx(foreign,spoof.ready.mailbox,wrongSender)),/source/);
assert.equal(spoof.endpoint.target.count,0);

const todoAttack=await open();
const todoAuth=await channel({key:todoAttack.ready.key,session:todoAttack.ready.session,
    source:todoAttack.ready.controller,destination:todoAttack.ready.mailbox,direction:REQUEST});
const [goodTodo]=await todoAuth.seal(1,{id:1,op:'TODO_ADD',title:'Do not execute'});
const badTodo=goodTodo.slice();badTodo[28]^=1;
await assert.rejects(todoAttack.endpoint.transfer(tx(todoAttack.client.guest,todoAttack.ready.mailbox,badTodo)),/HMAC/);
assert.equal(todoAttack.endpoint.target.count,0);
assert.equal((await execute(todoAttack,'TODO_LIST')).todo.items.length,0);

const fault=await Endpoint.open({A:mods.A,B:mods.A},manifest,bootstrap(JSON.stringify({type:'RADIO_HELLO',controller:newId(),resume:null})));
const faultClient=await controller(mods.A,manifest.A,fault.ready.controller,fault.ready);
const rejected=await execute({endpoint:fault.endpoint,client:faultClient},'UPDATE',{slot:'B'});
assert.equal(rejected.ok,false);assert.equal(rejected.revision,1);assert.match(rejected.text,/Automatic rollback/);
console.log('PASS RADIO ADMIN actual native unicast/fragmentation, VM restart, remote reboot, A/B update/rollback, fresh guest memory, stable controller/mailbox, tampered HMAC, replay, wrong native sender and failed candidate');
