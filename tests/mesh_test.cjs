'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const {meshRequest, dispatch, NEITH_PIN, CORE_PIN} = require('../tools/runtime_job.cjs');
const {VirtualRadio, CAPACITY} = require('../tools/virtual_radio.cjs');

const mesh = (nodes, commands, links) => ({version: 2, nodes, ...(links === undefined ? {} : {links}), commands});
const encode = value => JSON.stringify(value);
const run = (nodes, commands, links) => dispatch(encode(mesh(nodes, commands, links)));
const tick = (rounds=3) => ({op:'mesh_tick', rounds});
const tx = (node,to,hex) => ({op:'neith_unicast',node,to,hex});
const rx = node => ({op:'neith_receive',node});
const broadcast = (node,hex) => ({op:'neith_broadcast',node,hex});
const euidPattern = /^(?:[0-9A-F]{2}:){7}[0-9A-F]{2}$/;
function packet(result, index, source, destination, hex) {
  const identities = new Map(result.nodes.map(n => [n.node, n.euid]));
  assert.deepEqual(result.results[index].packet, {
    source, destination, hex, source_euid: identities.get(source),
    destination_euid: destination === 'broadcast' ? 'FF:FF:FF:FF:FF:FF:FF:FF' : identities.get(destination)
  });
}
function distinct(result) {
  const ids = result.nodes.map(n => n.euid);
  for (const id of ids) {
    assert.match(id,euidPattern);
    assert.notEqual(id,'00:00:00:00:00:00:00:00');
    assert.notEqual(id,'FF:FF:FF:FF:FF:FF:FF:FF');
  }
  assert.equal(new Set(ids).size, ids.length);
}


for (const value of [
  mesh([], [tick()]), mesh([1,1],[tick()]), mesh([0],[tick()]),
  mesh([1.5],[tick()]), mesh([4294967296],[tick()]),
  mesh(Array.from({length:9},(_,i)=>i+1),[tick()]),
  mesh([1,2],[tick()],[[1,1]]), mesh([1,2],[tick()],[[1,3]]),
  mesh([1,2],[tick()],[[1,2],[2,1]]), mesh([1],[tick()],null),
  mesh([1],[tick()], [[1]]), mesh([1],[{op:'mesh_tick',rounds:17}]),
  mesh([1],[{op:'mesh_tick',step_ms:0}]),
  mesh([1],Array.from({length:17},()=>tick(16))),
  mesh([1],Array.from({length:65},()=>tick())),
  mesh([1], [tx(1,2,'')]), mesh([1],[rx(2)]),
  mesh([1], [tx(1,1,'ff'.repeat(225))]), mesh([1],[broadcast(1,'xx')]),
  mesh([1],[{op:'neith_unicast',node:1,to:1,hex:'00',shell:'whoami'}]),
  mesh([1],[{op:'vm_allow',node:1,id:81}]),
  mesh([1],[{op:'vm_call',node:1,id:88}]),
  mesh([1],[{op:'neith_receive_vm_input',node:1,path:'/etc/passwd'}]),
  mesh([1],[{op:'neith_send_vm_output',node:1,to:2}]),
  {...mesh([1],[tick()]),host:'internet'}
]) assert.throws(()=>meshRequest(encode(value)), JSON.stringify(value).slice(0,200));

// Exact byte transport: no self-RX, FIFO wrap, atomic fanout backpressure.
const bus = new VirtualRadio([1,2,3,4],[[1,2],[1,3]],3);
const [a,b,c,d] = [1,2,3,4].map(id=>bus.endpoint(id));
assert.equal(a.rx(),-1); assert.equal(d.tx(0),0);
for (const byte of [0,126,255]) assert.equal(a.tx(byte),1);
assert.equal(a.tx(42),0); assert.equal(b.rx(),0);
assert.equal(a.tx(42),0); // c still full: b must not receive a partial fanout
assert.equal(c.rx(),0); assert.equal(a.tx(42),1);
for (const byte of [126,255,42]) {assert.equal(b.rx(),byte);assert.equal(c.rx(),byte);}
assert.equal(b.rx(),-1); assert.equal(c.rx(),-1); assert.equal(a.rx(),-1);
assert.equal(a.tx(256),0); assert.equal(a.tx(-1),0);
assert.equal(bus.stats()[0].tx_bytes,4); assert.equal(bus.stats()[0].tx_rejected,4);
console.log('PASS mesh schema, bounded radio FIFO, backpressure and fanout');
if (process.argv.includes('--schema-only')) process.exit(0);

// Real two-hop topology including an unreachable fourth node. Escaping and 0xff.
const route = run([1,2,3,4],[
  tick(), tx(1,3,'507e7d00ff'),tick(5), rx(3),rx(2),rx(1),rx(4),
  broadcast(3,'4142'),tick(5),rx(1),rx(2),rx(3),rx(4),tick(),rx(1),rx(2),
  {op:'radio_stats'}
],[[1,2],[2,3]]);
assert.equal(route.status,'ok',JSON.stringify(route));
assert.equal(route.core_commit,CORE_PIN); assert.equal(route.neith_commit,NEITH_PIN);
distinct(route); packet(route,3,1,3,'507e7d00ff');
for (const i of [4,5,6,11,12,14,15]) assert.equal(route.results[i].packet,null);
for (const i of [9,10]) packet(route,i,3,'broadcast','4142');
assert.ok(route.radio[1].tx_bytes > 43); // relay sent more than HELLO
assert.equal(route.radio[3].rx_bytes,0);
assert.ok(route.cold_boot_ms < 1000);

// PVM Console contract -> real NEITH -> real NEITH -> PVM Console contract.
// Independent Core registry, storage and live VM states remain per node.
const pvm = run([1,2,3],[
  tick(), {op:'vm_call',node:1,id:24,hex:'434c49434b'},
  {op:'neith_send_vm_output',node:1,to:3},tick(5),
  {op:'neith_receive_vm_input',node:3},
  {op:'vm_call',node:3,id:23,hex:'05000000'},
  {op:'vm_call',node:2,id:23,hex:'05000000'},
  {op:'vm_output',node:1},
  {op:'vm_call',node:1,id:42,hex:'0161616263'},
  {op:'vm_call',node:1,id:44,hex:'61'},
  {op:'vm_call',node:2,id:44,hex:'61'},
  {op:'vm_call',node:3,id:81},
  {op:'core_status',node:3}
],[[1,2],[2,3]]);
assert.equal(pvm.status,'ok',JSON.stringify(pvm));
distinct(pvm); packet(pvm,4,1,3,'434c49434b');
assert.ok(pvm.nodes.every(n => !route.nodes.some(old => old.euid === n.euid)));
assert.equal(pvm.results[5].abi_status,0); assert.equal(pvm.results[5].hex,'05000000434c49434b');
assert.equal(pvm.results[6].hex,'00000000'); assert.equal(pvm.results[7].hex,'');
assert.equal(pvm.results[9].hex,'0003000000616263'); assert.equal(pvm.results[10].hex,'0100000000');
assert.equal(pvm.results[11].abi_status,-3);
assert.match(pvm.results[12].text,/framebuffer 0 bytes/);

// The public copy/paste example is itself a FAST acceptance fixture.
const example = dispatch(fs.readFileSync(path.join(__dirname,'../examples/runtime/mesh.json'),'utf8'));
assert.equal(example.status,'ok',JSON.stringify(example));
assert.equal(example.results[9].hex,'05000000434c49434b');
assert.equal(example.results[11].packet,null);
packet(example,14,3,'broadcast','504f434b45544f53');
assert.equal(example.results[16].packet,null);

// 8 separately booted guests; a 7-link chain; max payload with escaped bytes.
const nodes = [1,2,3,4,5,6,7,0xffffffff];
const chain = nodes.slice(0,-1).map((id,i)=>[id,nodes[i+1]]);
const payload = '7d7e00ff'.repeat(56);
const large = run(nodes,[tick(8),tx(nodes[0],nodes[7],payload),tick(16),rx(nodes[7]),tick(3),rx(nodes[7])],chain);
assert.equal(large.status,'ok',JSON.stringify(large));
distinct(large); packet(large,3,1,0xffffffff,payload);
assert.equal(large.results[5].packet,null);
assert.equal(large.nodes.length,8); assert.ok(large.cold_boot_ms<1000);
for (const boot of large.nodes) assert.ok(boot.cold_boot_ms<1000);

// The reported EUID must be the actual read-only registry and NEITH address.
const identities = run(nodes,nodes.flatMap(node => [
  {op:'registry_get',node,path:'/IDENTITY/euid'}, {op:'registry_get',node,path:'/NEITH/address'}
]));
assert.equal(identities.status,'ok'); distinct(identities);
for (let i=0;i<nodes.length;i++) {
  for (const row of identities.results.slice(i*2,i*2+2)) assert.ok(row.text.includes(identities.nodes[i].euid), row.text);
}
assert.ok(identities.nodes.every(n => !large.nodes.some(old => old.euid === n.euid)));

// Zero-length data remains distinguishable from an empty inbox.
const zero = run([1],[tx(1,1,''),rx(1),rx(1)],[]);
packet(zero,1,1,1,'');
assert.equal(zero.results[2].packet,null);
const disconnected = run([1,2],[tx(1,2,'01')],[]);
assert.equal(disconnected.status,'command_failed');assert.equal(disconnected.radio[0].tx_rejected,1);

// Twenty sequential deliveries through the same guests, no reboot or duplicate.
const load = [tick()];
for(let i=0;i<20;i++) load.push(tx(1,3,Buffer.from([i,0x7d,0x7e]).toString('hex')),tick(),rx(3));
load.push(tick(),rx(3),rx(2));
const repeated=run([1,2,3],load,[[1,2],[2,3]]);
assert.equal(repeated.status,'ok',JSON.stringify(repeated));
for(let i=0;i<20;i++) packet(repeated,3+3*i,1,3,Buffer.from([i,0x7d,0x7e]).toString('hex'));
assert.equal(repeated.results.at(-2).packet,null);assert.equal(repeated.results.at(-1).packet,null);
// Overload is bounded, visible and never silently reported as delivered.
const overloaded=run([1,2],Array.from({length:20},()=>tx(1,2,payload)));
assert.equal(overloaded.status,'command_failed');
assert.equal(overloaded.radio[1].queued_bytes,CAPACITY);
assert.ok(overloaded.radio[0].tx_rejected>0);
console.log(`PASS real NEITH: relay, broadcast, isolation, PVM console, 8-node chain, 20/20 payloads, saturation; 8-node cold boot ${large.cold_boot_ms.toFixed(2)} ms, 20-packet batch ${repeated.wall_ms.toFixed(2)} ms`);
