'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const {performance} = require('node:perf_hooks');
const {spawnSync} = require('node:child_process');
const path = require('node:path');
const {request, githubRequest, execute, boot, OWNER_ID} = require('../tools/runtime_job.cjs');
const {allocator, format, words} = require('../tools/euid.cjs');
const batch = commands => JSON.stringify({version: 1, commands});
const run = commands => execute(request(batch(commands)));

// Always execute the schema and authorization tests, including the FAST target
// before any compiler or network dependencies are involved.
for (const value of [null, [], {version: 2, commands: []}, {version: 1, commands: []},
  {version: 1, commands: [{op:'vm_allow', id:81}]},
  {version: 1, commands: [{op:'vm_load', path:'/etc/passwd'}]},
  {version: 1, commands: [{op:'registry_get', path:'/version\nreset'}]},
  {version: 1, commands: [{op:'vm_call', id:'83'}]},
  {version: 1, commands: [{op:'vm_call', id:83, hex:'12xx'}]},
  {version: 1, commands: [{op:'vm_call', id:88}]},
  {version: 1, commands: [{op:'vm_memory', offset:511, count:2}]},
  {version: 1, commands: [{op:'vm_event',type:20,x:0,y:0}]},
  {version: 1, commands: [{op:'vm_load',hex:'aa'.repeat(769)}]},
  {version: 1, commands: [{op:'version',shell:'whoami'}]},
  {version: 1, commands: Array.from({length:33},()=>({op:'version'}))}]) {
  assert.throws(() => request(JSON.stringify(value)));
}
const event = {action:'opened', sender:{id:OWNER_ID}, issue:{user:{id:OWNER_ID}, number:1, title:'[PocketOS Run] test', body:batch([{op:'version'}])}};
assert.equal(githubRequest(event, ''), event.issue.body);
assert.throws(()=>githubRequest({...event, sender:{id:123}}, ''));
assert.throws(()=>githubRequest({...event, action:'edited'}, ''));
assert.throws(()=>githubRequest({...event, issue:{...event.issue,user:{id:123}}}, ''));
assert.throws(()=>githubRequest({inputs:{request:event.issue.body}}, '123'));
assert.equal(githubRequest({inputs:{request:event.issue.body}}, String(OWNER_ID)), event.issue.body);
assert.equal(request(event.issue.body).length, 1);
const values = [0n, 0xffffffffffffffffn, 0xfedcba9876543210n, 0xfedcba9876543210n, 1n];
const allocate = allocator(() => values.shift());
assert.equal(allocate(),0xfedcba9876543210n);
assert.equal(allocate(),1n);
assert.equal(format(1n),'00:00:00:00:00:00:00:01');
assert.equal(format(0xfedcba9876543210n),'FE:DC:BA:98:76:54:32:10');
assert.deepEqual(words(0xfedcba9876543210n),[0x76543210,0xfedcba98]);
assert.throws(allocator(()=>0n),/Unable to allocate/);
assert.throws(allocator(()=>{throw Error('entropy unavailable');}),/entropy unavailable/);
assert.throws(()=>format(0n)); assert.throws(()=>words(0xffffffffffffffffn));
console.log('PASS Runtime schema, GitHub authorization and boot EUID allocation');
if (process.argv.includes('--schema-only')) process.exit(0);

const one = run([{op:'version'}, {op:'core_status'}, {op:'registry_get', path:'/version'}, {op:'registry_list',prefix:'/SYSINFO'},
  {op:'vm_call',id:80},{op:'vm_call',id:83},{op:'vm_call',id:84},{op:'vm_call',id:81},{op:'vm_call',id:55},
  {op:'vm_input',hex:'6869'},{op:'vm_call',id:23,hex:'02000000'}, {op:'vm_call',id:24,hex:'6869'},{op:'vm_output'},
  {op:'vm_call',id:42,hex:'0161616263'}, {op:'vm_call',id:44,hex:'61'}, {op:'vm_call',id:43,hex:'016178797a'}, {op:'vm_call',id:44,hex:'61'},
  {op:'vm_call',id:44,hex:Buffer.from('../secret').toString('hex')}]);
assert.equal(one.status,'ok');
assert.match(one.results[0].text,/PocketOS 1\.1\.0/);
assert.match(one.results[1].text,/framebuffer 0 bytes/);
assert.match(one.results[2].text,/\/version = 1\.1\.0/);
assert.match(one.results[3].text,/SYSINFO\/version/);
for (const index of [4,5,6,10,11,13,14,15,16]) assert.equal(one.results[index].abi_status,0);
assert.equal(one.results[5].hex.length,16);
assert.equal(one.results[6].hex.length,16);
assert.equal(one.results[7].abi_status,-3);
assert.equal(one.results[8].abi_status,-3);
assert.equal(one.results[10].hex,'020000006869');
assert.equal(one.results[12].hex,'6869');
assert.equal(one.results[14].hex,'0003000000616263');
assert.equal(one.results[16].hex,'000300000078797a');
assert.notEqual(one.results[17].abi_status,0);
const identity = run([{op:'registry_get',path:'/IDENTITY/euid'}, {op:'registry_get',path:'/NEITH/address'},
  {op:'registry_list',prefix:'/IDENTITY'}, {op:'registry_get',path:'/IDENTITY/euid'}]);
assert.equal(identity.status,'ok');
assert.match(identity.euid,/^(?:[0-9A-F]{2}:){7}[0-9A-F]{2}$/);
for (const row of identity.results) assert.ok(row.text.includes(identity.euid),row.text);
assert.notEqual(identity.euid,one.euid);
// Check reserved values on the real guest boot boundary, and round-trip
// an exact >2^63 value rather than trusting a randomly selected test address.
const exact = new WebAssembly.Instance(new WebAssembly.Module(fs.readFileSync(path.join(__dirname,'../build/runtime/PocketOS.wasm'))),{rod_host:{
  monotonic_us:()=>process.hrtime.bigint()/1000n, utc_seconds:()=>1767225600n,
  utc_date:()=>20260101, radio_tx:()=>0, radio_rx:()=>-1
}}).exports;
exact.__wasm_call_ctors();
assert.equal(exact.rod_init(0n),0);
assert.equal(exact.rod_init(0xffffffffffffffffn),0);
assert.equal(exact.rod_init(0xfedcba9876543210n),1);
const key = Buffer.from('/IDENTITY/euid');
new Uint8Array(exact.memory.buffer).set(key,exact.rod_input());
assert.equal(exact.rod_exec(3,key.length,0,0,0,0,0,0),1);
assert.match(Buffer.from(exact.memory.buffer,exact.rod_text(),exact.rod_text_size()).toString(),/FE:DC:BA:98:76:54:32:10/);
const guarded = boot();
assert.equal(guarded.w.rod_init(42n),0); // a live instance cannot be re-identified
assert.equal(guarded.w.rod_exec(14,0,42,0,0,0,0,0),0); // retired NEITH init dispatch
const freshIdentity = new Set([identity.euid,one.euid,format(guarded.euid)]);
assert.equal(freshIdentity.size,3);
// A second independent instance must not see the first instance's RAM files.
assert.equal(run([{op:'vm_call',id:44,hex:'61'}]).results[0].hex,'0100000000');

// Core assembler fixture: INIT writes 1; TICK increments; Event and Exit halt.
const header = Buffer.alloc(16);header.write('PVM1');header.writeUInt16LE(16,4);
const code = Buffer.from([9,0,0,1,0,0,0,9,4,0,1,0,0,0,0,0x0a,0,0,0,0,4,0,0,0]);
header.writeUInt16LE(code.length,6);header.writeUInt16LE(15,10);header.writeUInt16LE(23,12);header.writeUInt16LE(23,14);
const pack = Buffer.concat([header,code]).toString('hex');
const life = run([{op:'vm_load',hex:pack},{op:'vm_start'},{op:'vm_tick'},{op:'vm_event',type:0,x:17,y:20},{op:'vm_memory',offset:0,count:8},{op:'vm_stop'},{op:'vm_status'}]);
assert.equal(life.status,'ok',JSON.stringify(life));
assert.equal(life.results[4].hex,'0200000001000000');
assert.match(life.results[6].text,/Exited/);
assert.equal(run([{op:'vm_load',hex:'504d'}]).status,'command_failed');
assert.equal(run([{op:'vm_memory',offset:0,count:4}]).status,'command_failed');
// Registry write is explicitly scoped to an ephemeral typed SYSINFO key.
function packageFor(body, memory=512, entries=[0,0,0,0]) {
  const h=Buffer.alloc(16);h.write('PVM1');h.writeUInt16LE(memory,4);h.writeUInt16LE(body.length,6);
  entries.forEach((v,i)=>h.writeUInt16LE(v,8+2*i));return Buffer.concat([h,body]).toString('hex');
}
const writeFps=packageFor(Buffer.concat([Buffer.from([6,0,0,2,25,0,0,0,5,0,0,7,10]),Buffer.from('SYSINFOtarget_fps'),Buffer.from([0])]),44);
const registry=run([{op:'vm_load',hex:writeFps},{op:'vm_start'},{op:'registry_get',path:'/SYSINFO/target_fps'},{op:'vm_stop'}]);
assert.equal(registry.status,'ok');assert.match(registry.results[2].text,/target_fps = 25/);
const writeIdentity=packageFor(Buffer.concat([Buffer.from([6,0,0,2,25,0,0,0,5,0,0,8,4]),Buffer.from('IDENTITYeuid'),Buffer.from([0])]),44);
assert.equal(run([{op:'vm_load',hex:writeIdentity},{op:'vm_start'}]).status,'command_failed');
const denied=packageFor(Buffer.concat([Buffer.from([4,0,0,6,9]),Buffer.from('SYSREGrow0_value'),Buffer.from([0])]),44);
assert.equal(run([{op:'vm_load',hex:denied},{op:'vm_start'}]).status,'command_failed');
// Stateful lease from the real PVM1 adapter: open, write on Update, close on Exit.
const u16=n=>{const b=Buffer.alloc(2);b.writeUInt16LE(n);return b;};
const constant=(at,bytes)=>Buffer.concat([Buffer.from([9]),u16(at),Buffer.from(bytes)]);
const contract=(id,address,length,capacity)=>Buffer.concat([Buffer.from([0x13]),...[id,address,length,128,capacity,64].map(u16)]);
const halt=Buffer.from([0]);
const init=Buffer.concat([constant(0,[2,108,111,103]),contract(41,0,4,5),halt]);
const update=Buffer.concat([Buffer.from([10]),u16(0),u16(129),u16(64),constant(4,[97,98,99,0]),contract(35,0,7,5),halt]);
const exit=Buffer.concat([contract(40,0,4,1),halt]);
const filePackage=packageFor(Buffer.concat([init,update,exit]),512,[0,init.length,init.length+update.length,init.length+update.length]);
const file=run([{op:'vm_load',hex:filePackage},{op:'vm_start'},{op:'vm_tick'},{op:'vm_stop'},{op:'vm_call',id:44,hex:'6c6f67'}]);
assert.equal(file.status,'ok',JSON.stringify(file));assert.equal(file.results[4].hex,'0003000000616263');

// Verify cold instantiation and actual readiness ten times, not an already-warm VM.
let max = 0;const samples=[];
for(let i=0;i<10;i++){const ready=boot();max=Math.max(max,ready.cold_boot_ms);samples.push(ready.cold_boot_ms);assert.ok(!freshIdentity.has(format(ready.euid)));freshIdentity.add(format(ready.euid));assert.ok(ready.core_boot_ms<100,`Core boot ${ready.core_boot_ms}ms`);assert.ok(ready.cold_boot_ms<1000,`Cold boot ${ready.cold_boot_ms}ms`);}
assert.ok(one.wall_ms<1000,`Local batch ${one.wall_ms}ms`);
// Include process launch, module read, compile, init, report and shutdown.
const fresh=[];
for(let i=0;i<5;i++) {
  const start=performance.now();
  const child=spawnSync(process.execPath,[path.join(__dirname,'../tools/runtime_job.cjs'),'--boot-probe'],{encoding:'utf8',timeout:1000});
  const wall=performance.now()-start;
  assert.equal(child.status,0,child.stderr || String(child.error));
  const probe = JSON.parse(child.stdout);
  assert.ok(probe.cold_boot_ms<1000);
  assert.ok(!freshIdentity.has(probe.euid)); freshIdentity.add(probe.euid);
  assert.ok(wall<1000,`Fresh process ${wall}ms`);fresh.push(wall);
}
console.log(`PASS five fresh Node processes: ${fresh.map(n=>n.toFixed(2)).join(', ')} ms`);
// A looping PVM package must fault within the pinned instruction/time budget.
const loopHeader=Buffer.alloc(16);loopHeader.write('PVM1');loopHeader.writeUInt16LE(4,4);loopHeader.writeUInt16LE(4,6);
loopHeader.writeUInt16LE(3,10);loopHeader.writeUInt16LE(3,12);loopHeader.writeUInt16LE(3,14);
const loopPack=Buffer.concat([loopHeader,Buffer.from([0x0c,0,0,0])]).toString('hex');
const runaway=run([{op:'vm_load',hex:loopPack},{op:'vm_start'}]);
assert.equal(runaway.status,'command_failed');assert.match(runaway.results[1].text,/BudgetExceeded/);
// All stable IDs can be addressed, while the policy denies privileged and non-provided devices.
for(let id=1;id<=87;id+=29){const commands=Array.from({length:Math.min(29,88-id)},(_,i)=>({op:'vm_call',id:id+i}));const r=run(commands);assert.equal(r.status,'ok');assert.equal(r.results.length,commands.length);for(const row of r.results)assert.ok(Number.isInteger(row.abi_status));}

console.log(`PASS real freestanding WASM: ${one.wasm_bytes} bytes; 10 cold boots ${samples.map(n=>n.toFixed(2)).join(', ')} ms; max ${max.toFixed(2)} ms; batch ${one.wall_ms.toFixed(2)} ms`);
