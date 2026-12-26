'use strict';
// Fixed-input, trusted 1,000-guest benchmark. Does not widen the public v2 ABI.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const {performance} = require('node:perf_hooks');
const {boot, CORE_PIN, NEITH_PIN} = require('../tools/runtime_job.cjs');
const {VirtualRadio, CAPACITY} = require('../tools/virtual_radio.cjs');
const {format, words} = require('../tools/euid.cjs');
const COUNT = 1000, WIDTH = 40, HEIGHT = 25, HOPS = 16, CENTER = 12 * WIDTH + 20;
const scenario = process.argv[2] || 'broadcast';
const profile = process.env.PROFILE || 'upstream-small';
assert(['broadcast','multihop','burst','saturation','storm','fan_in'].includes(scenario));
assert(['upstream-small','experimental-128-sources','experimental-1024-sources'].includes(profile));
const ids = Array.from({length: COUNT}, (_, i) => i);
const star = scenario === 'fan_in';
const links = star ? ids.slice(1).map(i => [0,i]) :
  ids.flatMap(i => [
    ...(i % WIDTH < WIDTH - 1 ? [[i,i+1]] : []),
    ...(i < COUNT - WIDTH ? [[i,i+WIDTH]] : [])
  ]);
const binary = fs.readFileSync(process.env.WASM || path.join(__dirname,'../build/runtime/PocketOS.wasm'));
const rssStart = process.memoryUsage().rss;
const net = new VirtualRadio(ids, links);
const distance = (a,b) => Math.abs(a % WIDTH - b % WIDTH) +
  Math.abs(Math.floor(a / WIDTH) - Math.floor(b / WIDTH));
const reachable = star ? [] : ids.map(id => ids.reduce((n, other) =>
  n + Number(other !== id && distance(id,other) <= HOPS), 0));

function command(w, op, args = [], data) {
  if (data) new Uint8Array(w.memory.buffer).set(data, w.rod_input());
  return w.rod_exec(op, data?.length ?? 0, args[0] ?? 0, args[1] ?? 0, 0, 0, 0, 0) === 1;
}
const bootStart = performance.now();
const nodes = ids.map(id => boot(binary, net.endpoint(id)));
const bootMs = performance.now() - bootStart;
const rssBoot = process.memoryUsage().rss;
const addresses = new Set(nodes.map(n => n.euid));
const memories = new Set(nodes.map(n => n.w.memory));
assert.equal(addresses.size, COUNT);
assert.equal(memories.size, COUNT);
const label = new Map(nodes.map((n,id) => [n.euid,id]));
const checkedAt = performance.now();
for (const n of nodes) {
  for (const p of ['/IDENTITY/euid','/NEITH/address']) {
    assert(command(n.w,3,[],Buffer.from(p)));
    const text = Buffer.from(n.w.memory.buffer,n.w.rod_text(),n.w.rod_text_size()).toString();
    assert(text.includes(format(n.euid)),text);
  }
  assert(command(n.w,1));
  assert(Buffer.from(n.w.memory.buffer,n.w.rod_text(),n.w.rod_text_size()).toString().includes('framebuffer 0 bytes'));
}
const guestBytes = nodes.reduce((sum,n) => sum + n.w.memory.buffer.byteLength, 0);
const sorted = nodes.map(n => n.cold_boot_ms).sort((a,b) => a-b);
const bootReport = {
  count:COUNT, distinct_euids:addresses.size, distinct_memories:memories.size,
  registry_matches:2*COUNT, headless_status_matches:COUNT, boot_ms:bootMs,
  verification_ms:performance.now()-checkedAt, per_node_p50_ms:sorted[499],
  per_node_p95_ms:sorted[949], max_node_ms:sorted[999],
  guest_linear_bytes:guestBytes, host_rss_before_bytes:rssStart,
  host_rss_after_boot_bytes:rssBoot, host_rss_boot_delta_bytes:rssBoot-rssStart,
  wasm_bytes:binary.length
};
console.log(JSON.stringify({scenario,profile,stage:'boot',boot:bootReport}));

const records = new Map(), phases = [];
let clock=0, seq=0, active=null;
const sum = (list,key) => list.reduce((v,p) => v+p[key],0);
const stats = () => net.stats();
function snapshot() {
  const values = stats();
  return {tx:sum(values,'tx_bytes'),rx:sum(values,'rx_bytes'),rejected:sum(values,'tx_rejected'),
    queued:sum(values,'queued_bytes'),peak:Math.max(...values.map(p => p.peak_queue))};
}
function begin(name,length) {
  assert.equal(active,null);
  active={name,length,start:performance.now(),virtualStart:clock,baseline:snapshot(),
    offered:0,accepted:0,expected:0,unique:0,duplicates:0,invalid:0,rx:0,drainLimits:0,
    latencyWall:[],latencyVirtual:[]};
}
function payload(number,from,to,length) {
  const b=Buffer.alloc(length);
  b.writeUInt32LE(number,0);
  b.writeUInt16LE(from,4);
  b.writeUInt16LE(to===null?65535:to,6);
  for(let i=8;i<length;i++) b[i]=(number*13+from*17+i*31)&255;
  return b;
}
function send(from,to) {
  assert(active);
  const number=++seq, data=payload(number,from,to,active.length);
  const rec={from,to,data,seen:new Set(),sentAt:performance.now(),virtual:clock,phase:active};
  records.set(number,rec);
  active.offered++;
  active.expected+=to===null?reachable[from]:1;
  if (command(nodes[from].w,to===null?16:15,to===null?[]:words(nodes[to].euid),data)) active.accepted++;
}
function receive(id) {
  const w=nodes[id].w;
  assert.equal(w.rod_exec(18,0,0,0,0,0,0,0),1);
  const size=w.rod_data_size();
  if(!size) return;
  assert(active,'Unexpected application packet during startup');
  active.rx++;
  if(size<24 || size>240){active.invalid++;return;}
  const b=Buffer.from(w.memory.buffer,w.rod_data(),size);
  const source=label.get(b.readBigUInt64LE(0)),destination=b.readBigUInt64LE(8);
  const dest=destination===0xffffffffffffffffn?null:label.get(destination);
  const rec=records.get(b.readUInt32LE(16));
  if(!rec || rec.phase!==active || source!==rec.from || dest!==rec.to ||
      (rec.to===null ? (id===rec.from || star || distance(rec.from,id)>HOPS) : id!==rec.to) ||
      !b.subarray(16).equals(rec.data)) {active.invalid++;return;}
  if(rec.seen.has(id)){active.duplicates++;return;}
  rec.seen.add(id);active.unique++;
  active.latencyVirtual.push(clock-rec.virtual);
  active.latencyWall.push(performance.now()-rec.sentAt);
}
function tick() {
  clock++;
  for(const id of ids) {
    // All 1,000 guests are serviced on every virtual millisecond, including
    // relays and idle guests. No selective shortcut or host-side routing.
    assert.equal(nodes[id].w.rod_exec(17,0,clock,0,0,0,0,0),1);
    receive(id);
  }
}
function drain(limit=2048) {
  for(let i=0;i<limit;i++) {
    tick();
    if(stats().every(p=>p.queued_bytes===0)) return;
  }
  if(active) active.drainLimits++;
  else throw Error('Discovery did not drain');
}
function percentile(a,p) {
  if(!a.length)return null;
  return [...a].sort((a,b)=>a-b)[Math.ceil(a.length*p)-1];
}
function finish() {
  const elapsed=performance.now()-active.start, radio=snapshot();
  const a=active;
  const report={name:a.name,payload_bytes:a.length,offered_packets:a.offered,
    locally_accepted_packets:a.accepted,locally_rejected_packets:a.offered-a.accepted,
    expected_deliveries:a.expected,unique_deliveries:a.unique,missing_deliveries:a.expected-a.unique,
    delivery_pct:a.unique*100/a.expected,duplicates:a.duplicates,invalid_packets:a.invalid,rx_packets:a.rx,
    wall_ms:elapsed,virtual_ms:clock-a.virtualStart,offered_per_second:a.offered*1000/elapsed,
    delivered_per_second:a.unique*1000/elapsed,payload_goodput_bytes_per_s:a.unique*a.length*1000/elapsed,
    latency_wall_p50_ms:percentile(a.latencyWall,.5),latency_wall_p95_ms:percentile(a.latencyWall,.95),
    latency_virtual_p95_ms:percentile(a.latencyVirtual,.95),
    radio_tx_bytes:radio.tx-a.baseline.tx,radio_rx_bytes:radio.rx-a.baseline.rx,
    radio_tx_rejected:radio.rejected-a.baseline.rejected,
    radio_peak_queue_bytes_lifetime:radio.peak,queued_after_bytes:radio.queued,drain_limit_hits:a.drainLimits};
  phases.push(report);
  console.log(JSON.stringify({scenario,profile,stage:'phase',phase:report}));
  assert.equal(a.unique+a.duplicates+a.invalid,a.rx);
  assert.equal(a.duplicates,0,'Unexpected duplicate delivery');
  assert.equal(a.invalid,0,'Unexpected invalid delivery');
  assert.equal(a.drainLimits,0,'Drain budget exceeded');
  assert.equal(radio.queued,0,'Queues not drained');
  active=null;
}
const neighbor = id => id % WIDTH === WIDTH-1 ? id-1 : id+1;
// HELLO traffic and possible discovery saturation in the star are measured
// separately, not counted as application traffic.
const startedAt=performance.now();
drain();
const discovery={wall_ms:performance.now()-startedAt,virtual_ms:clock,...snapshot()};
const trafficStart=performance.now();
switch(scenario) {
case 'broadcast':
  begin('single-source-broadcast',64);
  for(let i=0;i<100;i++){send(CENTER,null);drain();}
  finish();
  break;
case 'multihop': {
  begin('eight-sources-6-to-14-hops',64);
  const routes=[[164,410],[205,490],[248,494],[287,80],[605,450],[642,362],[689,455],[724,890]];
  // Validate exact measured topology distances rather than assuming reachability.
  for(const [a,b] of routes)assert(distance(a,b)>=6&&distance(a,b)<=14);
  for(let i=0;i<200;i++){send(...routes[i%routes.length]);drain();}
  finish();
  break;
}
case 'burst':
  begin('1000-origin-neighbor-bursts',64);
  for(let round=0;round<10;round++){
    for(const id of ids)send(id,neighbor(id));
    drain();
  }
  finish();
  break;
case 'saturation':
  begin('20000-max-size-no-rx-service',224);
  for(let i=0;i<20000;i++){const id=i%COUNT;send(id,neighbor(id));}
  drain();
  finish();
  assert.ok(phases[0].locally_rejected_packets>0,'Expected FIFO backpressure');
  assert.equal(phases[0].radio_peak_queue_bytes_lifetime,CAPACITY);
  // Same guests and state, after the load (not reset or re-instantiated).
  begin('same-network-post-overload',64);
  for(const id of ids)send(id,neighbor(id));
  drain();
  finish();
  break;
case 'storm':
  begin('1000-simultaneous-broadcast-origins',64);
  for(const id of ids)send(id,null);
  drain();
  finish();
  break;
case 'fan_in':
  begin('999-origin-paced-star',64);
  // Group of 16 frames (< 4KiB) to keep FIFO pressure out of this source test.
  for(let round=0;round<3;round++) {
    for(let i=1;i<COUNT;i++){
      send(i,0);
      if(i%16===0)drain();
    }
    drain();
  }
  finish();
  assert.equal(phases[0].locally_rejected_packets,0,'Fan-in must not saturate TX');
  assert.equal(phases[0].radio_tx_rejected,0,'Fan-in must isolate source windows');
  break;
}
const report={scenario,profile,stage:'complete',core_commit:CORE_PIN,neith_commit:NEITH_PIN,
  boot:bootReport,topology:{nodes:COUNT,links:links.length,type:star?'star':'25x40 grid',hop_budget:HOPS},
  discovery,phases,queue_capacity_bytes:CAPACITY,traffic_wall_ms:performance.now()-trafficStart,
  guest_linear_bytes_end:nodes.reduce((sum,n)=>sum+n.w.memory.buffer.byteLength,0),
  host_rss_end_bytes:process.memoryUsage().rss,host_peak_rss_bytes:process.resourceUsage().maxRSS*1024,
  total_wall_ms:performance.now()-bootStart};
console.log(JSON.stringify(report));
