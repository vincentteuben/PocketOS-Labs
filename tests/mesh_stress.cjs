'use strict';
// Trusted benchmark harness; drives the actual runtime ABI, never the public job schema.
const fs = require('node:fs');
const path = require('node:path');
const assert = require('node:assert/strict');
const {performance} = require('node:perf_hooks');
const {boot, CORE_PIN, NEITH_PIN} = require('../tools/runtime_job.cjs');
const {VirtualRadio, CAPACITY} = require('../tools/virtual_radio.cjs');
const {format, words} = require('../tools/euid.cjs');
const bytes=fs.readFileSync(process.env.WASM || path.join(__dirname,'../build/runtime/PocketOS.wasm'));
const scenario=process.argv[2] || 'broadcast';
const ids=Array.from({length:100},(_,i)=>i);
const links=ids.flatMap(i=>[...(i%10<9?[[i,i+1]]:[]),...(i<90?[[i,i+10]]:[])]);
const net=new VirtualRadio(ids,links);
function call(w,op,args=[],data=Buffer.alloc(0)) {
  new Uint8Array(w.memory.buffer).set(data,w.rod_input());
  return w.rod_exec(op,data.length,...Array.from({length:6},(_,i)=>args[i]??0))===1;
}
const before=process.memoryUsage().rss,t0=performance.now();
const nodes=ids.map(id=>boot(bytes,net.endpoint(id)));
const bootMs=performance.now()-t0, rssBoot=process.memoryUsage().rss;
assert.equal(new Set(nodes.map(n=>n.euid)).size,100);
assert.equal(new Set(nodes.map(n=>n.w.memory)).size,100);
const label=new Map(nodes.map((n,id)=>[n.euid,id]));
for (const n of nodes) {
  for (const p of ['/IDENTITY/euid','/NEITH/address']) {
    assert(call(n.w,3,[],Buffer.from(p)));
    const text=Buffer.from(n.w.memory.buffer,n.w.rod_text(),n.w.rod_text_size()).toString();
    assert(text.includes(format(n.euid)),text);
  }
  assert(call(n.w,1));
  assert(Buffer.from(n.w.memory.buffer,n.w.rod_text(),n.w.rod_text_size()).toString().includes('framebuffer 0 bytes'));
}
const guestMemory=nodes.reduce((sum,n)=>sum+n.w.memory.buffer.byteLength,0);
const sorted=nodes.map(n=>n.cold_boot_ms).sort((a,b)=>a-b);
const sum=(list,k)=>list.reduce((v,p)=>v+p[k],0);
const bootReport={count:100,distinct_euids:100,distinct_memories:100,registry_matches:200,headless_status_matches:100,boot_ms:bootMs,per_node_p50_ms:sorted[49],per_node_p95_ms:sorted[94],max_node_ms:sorted[99],guest_linear_bytes:guestMemory,rss_boot_delta_bytes:rssBoot-before,wasm_bytes:bytes.length};
console.log(JSON.stringify({scenario,boot:bootReport}));
let clock=0,ticks=0,rxCount=0,expectedTotal=0,unique=0,duplicates=0,invalid=0,accepted=0,offered=0,queuedAfter=0,limitHits=0;
const latencyWall=[],latencyVirtual=[];
const records=new Map();
let length=64;
function payload(seq,from,to) {
  // Payload includes immutable sequence, source, target and deterministic binary pattern.
  const b=Buffer.alloc(length);
  b.writeUInt32LE(seq,0); b.writeUInt16LE(from,4);b.writeUInt16LE(to===null?65535:to,6);
  for(let i=8;i<b.length;i++) b[i]=(seq*13+from*17+i*31)&255;
  return b;
}
function send(from,to) {
  const seq=++offered, data=payload(seq,from,to);
  const expected=to===null?ids.filter(i=>i!==from && Math.abs(i%10-from%10)+Math.abs(Math.floor(i/10)-Math.floor(from/10))<=16):[to];
  const rec={seq,from,to,data,expected:new Set(expected),seen:new Set(),sentAt:performance.now(),virtual:clock};
  records.set(seq,rec); expectedTotal+=expected.length;
  const ok=call(nodes[from].w,to===null?16:15,to===null?[]:words(nodes[to].euid),data);
  if(ok)accepted++;
}
function receive(id) {
  const w=nodes[id].w;
  assert(call(w,18));
  const size=w.rod_data_size();
  if(!size) return;
  rxCount++;
  const b=Buffer.from(w.memory.buffer,w.rod_data(),size);
  if(size!==16+length){invalid++;return;}
  const source=label.get(b.readBigUInt64LE(0)),destEuid=b.readBigUInt64LE(8),dest=destEuid===0xffffffffffffffffn?null:label.get(destEuid);
  const rec=records.get(b.readUInt32LE(16));
  if(!rec||source!==rec.from||dest!==rec.to||!rec.expected.has(id)||!b.subarray(16).equals(rec.data)) {invalid++;return;}
  if(rec.seen.has(id)){duplicates++;return;}
  rec.seen.add(id); unique++;
  latencyVirtual.push(clock-rec.virtual); latencyWall.push(performance.now()-rec.sentAt);
}
function tick(track=true) {
  clock++;ticks++;
  for(const id of ids) {
    assert(call(nodes[id].w,17,[clock]));
    if(track)receive(id);
  }
}
function drain(track=true) {
  for(let i=0;i<80;i++){
    tick(track);
    if(net.stats().every(p=>p.queued_bytes===0))return;
  }
  limitHits++;
}
// Initial discovery HELLOs are excluded from stress radio-byte deltas.
drain(false);
const radioBefore=net.stats(),start=performance.now(),startClock=clock,startTicks=ticks;
if(scenario==='broadcast') {
  // Center of 10x10 grid is within the 16-hop budget of every other node.
  for(let i=0;i<100;i++){send(44,null);drain();}
} else if(scenario==='paced') {
  // 100 different EUIDs, one packet at a time, direct-neighbor targets.
  for(let round=0;round<10;round++) for(const id of ids) {
    send(id,id%10===9?id-1:id+1);drain();
  }
} else if(scenario==='burst') {
  // Same target mix as paced, all origins offer a packet before any node ticks.
  for(let round=0;round<10;round++){
    for(const id of ids)send(id,id%10===9?id-1:id+1);
    drain();
  }
} else if(scenario==='multihop') {
  // Eight origins, recipients six to fourteen Manhattan hops away.
  const origins=[11,12,13,14,21,22,23,24];
  for(let i=0;i<1000;i++){
    const from=origins[i%origins.length];
    const to=99-from;
    send(from,to);drain();
  }
} else if(scenario==='many_sources') {
  // 100 different broadcasting EUIDs, one at a time: pressure on replay/source windows.
  for(const id of ids){send(id,null);drain();}
} else if(scenario==='fan_in') {
  // 99 senders, all targeting the central node, 10 messages each; no FIFO burst.
  for(let round=0;round<10;round++)for(const id of ids)if(id!==44){send(id,44);drain();}
} else if(scenario==='saturation') {
  // No RX servicing between 1000 maximum-size sends: force bounded FIFO refusal.
  length=224;
  for(let i=0;i<1000;i++){const id=i%100;send(id,id%10===9?id-1:id+1);}
  drain();
} else throw Error('Unknown scenario');
drain();
const elapsed=performance.now()-start;
const after=net.stats();
queuedAfter=sum(after,'queued_bytes');
function percentile(a,p){if(!a.length)return null;return [...a].sort((a,b)=>a-b)[Math.ceil(a.length*p)-1];}
const report={scenario,profile:process.env.PROFILE||'upstream-small',core_commit:CORE_PIN,neith_commit:NEITH_PIN,boot:bootReport,
 topology:{nodes:100,links:links.length,grid:'10x10'},payload_bytes:length,offered_packets:offered,locally_accepted_packets:accepted,locally_rejected_packets:offered-accepted,
 expected_deliveries:expectedTotal,unique_deliveries:unique,missing_deliveries:expectedTotal-unique,delivery_pct:unique*100/expectedTotal,
 duplicates,invalid_packets:invalid,rx_packets:rxCount,wall_ms:elapsed,virtual_ms:clock-startClock,tick_rounds:ticks-startTicks,
 offered_per_second:offered*1000/elapsed,delivered_per_second:unique*1000/elapsed,payload_goodput_bytes_per_s:unique*length*1000/elapsed,
 latency_wall_p50_ms:percentile(latencyWall,.5),latency_wall_p95_ms:percentile(latencyWall,.95),latency_virtual_p95_ms:percentile(latencyVirtual,.95),
 radio_tx_bytes:sum(after,'tx_bytes')-sum(radioBefore,'tx_bytes'),radio_rx_bytes:sum(after,'rx_bytes')-sum(radioBefore,'rx_bytes'),
 radio_tx_rejected:sum(after,'tx_rejected')-sum(radioBefore,'tx_rejected'),radio_peak_queue_bytes:Math.max(...after.map(p=>p.peak_queue)),
 queue_capacity_bytes:CAPACITY,queued_after_bytes:queuedAfter,drain_limit_hits:limitHits,rss_end_bytes:process.memoryUsage().rss};
assert.equal(unique+duplicates+invalid,rxCount);
console.log(JSON.stringify(report));
// Loss under overload is a measurement, not a claim that the mesh guarantees
// delivery. Integrity, independent boot and bounded drainage are hard gates.
assert.equal(duplicates,0,'Unexpected duplicate application delivery');
assert.equal(invalid,0,'Unexpected invalid application delivery');
assert.equal(queuedAfter,0,'Undrained radio queues');
assert.equal(limitHits,0,'Drain budget exceeded');
if (['broadcast','paced','burst'].includes(scenario)) assert.equal(unique,expectedTotal);
if (scenario==='saturation') {
  assert.ok(accepted<offered,'No backpressure under deliberate saturation');
  assert.equal(report.radio_peak_queue_bytes,CAPACITY);
}
