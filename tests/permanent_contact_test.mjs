import assert from 'node:assert/strict';
import {existsSync,readFileSync} from 'node:fs';
import {parse,resumeState,Supervisor,DEMO,MAX_OPS} from '../tools/permanent-contact/supervisor.mjs';
import {service} from '../tools/permanent-contact/service.mjs';
import {upgrade,sha} from '../tools/permanent-contact/releases.mjs';
// FAST remains useful after the hosted free trial is closed.
const wallClock=Date.now;
Date.now=()=>Math.min(wallClock(),Date.parse('2027-01-30T12:00:00Z'));
const request=(id,op,extra={})=>parse(JSON.stringify({id,op,...extra}));
for(const r of [
    {},{id:1,op:'SHELL'},{id:1,op:'UPDATE',slot:'https://example.com/a.wasm'},
    {id:1,op:'INFO',shell:'whoami'},{id:1,op:'VM_LOAD',hex:'aa'.repeat(769)},
    {id:1,op:'REGISTRY',path:'/path\nexec'}, {id:66,op:'PING'},
    {id:1,op:'HELLO',resume:{euid:'0000000000000000',active:'A',previous:null}},
    {id:1,op:'HELLO',resume:{euid:'0000000000000001',active:'A',previous:'A'}}
])assert.throws(()=>parse(JSON.stringify(r)));
assert.throws(()=>parse(' '.repeat(4097)));
assert.equal(request(1,'HELLO',{resume:null}).op,'HELLO');
assert.equal(resumeState({euid:'0000000000000001',active:'B',previous:'A'}).active,'B');
const app=service({}, {}, '<h1>PC</h1>');
assert.equal((await app.fetch(new Request('https://private.example/'))).status,200);
assert.equal((await app.fetch(new Request('https://private.example/admin',{headers:{upgrade:'websocket',origin:'https://foreign.example'}}))).status,403);
assert.equal((await app.fetch(new Request('https://private.example/admin',{method:'POST'}))).status,404);
assert.equal((await app.fetch(new Request('https://private.example/other'))).status,404);
console.log('PASS PC strict admin protocol, bounds and cross-origin rejection');
const path=new URL('../build/runtime/PocketOS.wasm',import.meta.url);
if(!existsSync(path)){console.log('SKIP native PC lifecycle (build runtime first)');process.exit(0);}
const a=readFileSync(path),b=upgrade(a);
assert.notEqual(sha(a),sha(b));
const modules={A:new WebAssembly.Module(a),B:new WebAssembly.Module(b)};
const manifest={A:{revision:1,sha256:sha(a),bytes:a.length},B:{revision:2,sha256:sha(b),bytes:b.length}};
const n=new Supervisor(modules,manifest,null);
let id=0;const cmd=(op,extra={})=>n.execute(request(++id,op,extra));
const original=n.status(), oldMemory=n.guest.w.memory;
assert.equal(original.revision,1);
assert.ok(cmd('PING').ok);
assert.match(cmd('INFO').text,/PocketOS/);
assert.match(cmd('REGISTRY',{path:'/IDENTITY/euid'}).text,new RegExp(original.euid));
assert.ok(cmd('RADIO').ok);
assert.ok(cmd('VM_LOAD',{hex:DEMO}).ok);
assert.ok(cmd('VM_START').ok);
assert.ok(cmd('VM_TICK').ok);
const restart=cmd('RESTART');assert.ok(restart.ok,restart.text);assert.equal(restart.boot_id,original.boot_id);
const reboot=cmd('REBOOT');assert.ok(reboot.ok,reboot.text);assert.notEqual(reboot.boot_id,original.boot_id);assert.notEqual(n.guest.w.memory,oldMemory);
assert.equal(reboot.euid,original.euid);
const updated=cmd('UPDATE',{slot:'B'});assert.ok(updated.ok,updated.text);assert.equal(updated.revision,2);assert.equal(n.guest.w.pc_revision(),2);assert.equal(updated.sha256,sha(b));assert.equal(updated.state.previous,'A');assert.notEqual(updated.boot_id,reboot.boot_id);
assert.ok(cmd('RADIO').ok);
const resumed=new Supervisor(modules,manifest,updated.state);assert.equal(resumed.status().revision,2);assert.equal(resumed.status().euid,original.euid);assert.notEqual(resumed.status().boot_id,updated.boot_id);
const rolled=cmd('ROLLBACK');assert.ok(rolled.ok,rolled.text);assert.equal(rolled.revision,1);assert.equal(typeof n.guest.w.pc_revision,'undefined');assert.equal(rolled.sha256,sha(a));assert.equal(rolled.euid,original.euid);assert.notEqual(rolled.boot_id,updated.boot_id);
assert.ok(cmd('LOG').events.some(e=>e.op==='ROLLBACK'));
const faulty=new Supervisor({A:modules.A,B:modules.A},manifest);
const before=faulty.status(),failed=faulty.execute(request(1,'UPDATE',{slot:'B'}));
assert.equal(failed.ok,false);assert.equal(failed.state.active,'A');assert.equal(failed.boot_id,before.boot_id);assert.match(failed.text,/Automatic rollback/);
assert.throws(()=>faulty.execute(request(1,'PING'))); // replay
const capped=new Supervisor(modules,manifest);
for(let i=1;i<=MAX_OPS;i++)assert.ok(capped.execute(request(i,'PING')).ok);
assert.throws(()=>capped.execute(request(MAX_OPS+1,'PING')));
console.log('PASS PC real WASM: native EUID + NEITH round trip, PVM restart, reboot, A→B executable update, B→A rollback, resume, rejected candidate, replay and cap');
console.log(JSON.stringify({A:manifest.A,B:manifest.B,euid_stable:rolled.euid===original.euid,boot_ids:[original.boot_id,reboot.boot_id,updated.boot_id,rolled.boot_id],radio:'native PASS'}));
