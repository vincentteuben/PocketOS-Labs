'use strict';
// Real PocketOS WASM guests, independent TODO state, virtual NEITH transport.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const {request, meshRequest, dispatch} = require('../tools/runtime_job.cjs');
const batch = commands => JSON.stringify({version:1,commands});
const mesh = (commands, todo_admin=[[1,3]]) => JSON.stringify({
  version:2, nodes:[1,2,3], links:[[1,2],[2,3]], todo_admin, commands
});
const tick = (rounds=8) => ({op:'mesh_tick',rounds});
const list = node => ({op:'todo_list',node});
const remote = command => ({op:'todo_remote',node:1,to:3,command});
const reply = {op:'todo_reply',node:1};
const get = (node,path) => ({op:'registry_get',node,path});

for (const command of [
  {op:'todo_add',title:''},{op:'todo_add',title:'A\n'},
  {op:'todo_add',title:'Ä'},{op:'todo_add',title:' '.repeat(24)},
  {op:'todo_add',title:'x'.repeat(25)},{op:'todo_set',id:0,state:'DONE'},
  {op:'todo_set',id:1,state:'done'},{op:'todo_remove',id:4294967296},
  {op:'todo_list',shell:'echo nope'},{op:'todo_pair',key:'secret'}
]) assert.throws(()=>request(batch([command])));
for (const commands of [
  [remote({op:'todo_list'})], [{...remote({op:'todo_list'}),node:2}],
  [{...remote({op:'todo_list'}),node:3,to:1}]
]) assert.throws(()=>meshRequest(mesh(commands,[])));
for (const pair of [null,[[1,1]],[[1,4]],[[1,3],[3,1]]])
  assert.throws(()=>meshRequest(mesh([tick()],pair)));
assert.equal(meshRequest(mesh([remote({op:'todo_add',title:'Check battery'})])).commands[0].code,23);
console.log('PASS TODO schema, explicit directed peer authorization and input bounds');
if (process.argv.includes('--schema-only')) process.exit(0);

// End-to-end: controller -> relay -> target; target services it during normal
// mesh ticks, not through a direct command to the target.
const commands = [
  tick(), list(1), list(2), list(3),
  {op:'todo_add',node:2,title:'Keep relay clean'},
  remote({op:'todo_add',title:'Update firmware'}),tick(),reply,
  remote({op:'todo_list'}),tick(),reply,
  remote({op:'todo_set',id:1,state:'RUNNING'}),tick(),reply,
  remote({op:'todo_set',id:1,state:'DONE'}),tick(),reply,
  get(3,'/TODO/count'),get(3,'/TODO/pending'),
  remote({op:'todo_list'}),tick(),reply,
  // An unpaired guest can send arbitrary Radio data, not an administrative request.
  {op:'neith_unicast',node:2,to:3,hex:Buffer.from('TOD1').toString('hex')+'0101000000'+'00'.repeat(8)},tick(),
  list(3),list(2),list(1),
  remote({op:'todo_remove',id:1}),tick(),reply,
  remote({op:'todo_list'}),tick(),reply,get(3,'/TODO/count'),
  {op:'neith_unicast',node:2,to:3,hex:'aabbcc'},tick(),{op:'neith_receive',node:3}
];
const r = dispatch(mesh(commands));
assert.equal(r.status,'ok',JSON.stringify(r));
const x = r.results;
const todo = index => x[index].todo;
for (const index of [1,2,3,26,32]) assert.deepEqual(todo(index).items,[]);
assert.equal(todo(7).status,'OK'); assert.equal(todo(7).id,1); assert.equal(todo(7).from,r.nodes[2].euid);
assert.deepEqual(todo(10).items,[{id:1,state:'PENDING',title:'Update firmware'}]);
assert.equal(todo(13).status,'OK'); assert.equal(todo(16).status,'OK');
assert.match(x[17].text,/TODO\/count = 1/); assert.match(x[18].text,/TODO\/pending = 0/);
assert.deepEqual(todo(21).items,[{id:1,state:'DONE',title:'Update firmware'}]);
assert.deepEqual(todo(24).items,todo(21).items);
assert.deepEqual(todo(25).items,[{id:1,state:'PENDING',title:'Keep relay clean'}]);
assert.equal(todo(29).status,'OK'); assert.match(x[33].text,/TODO\/count = 0/);
assert.equal(x[36].packet.hex,'aabbcc'); assert.equal(x[36].packet.source,2);

const fresh = dispatch(batch([{op:'todo_list'},{op:'registry_get',path:'/TODO/count'}]));
assert.deepEqual(fresh.results[0].todo.items,[]);
assert.match(fresh.results[1].text,/TODO\/count = 0/);
function packageFor(body) {
  const h=Buffer.alloc(16); h.write('PVM1'); h.writeUInt16LE(44,4);
  h.writeUInt16LE(body.length,6); return Buffer.concat([h,body]).toString('hex');
}
const readCount = packageFor(Buffer.concat([Buffer.from([4,0,0,4,5]),Buffer.from('TODOcount'),Buffer.from([0])]));
const pvmRead = dispatch(batch([{op:'todo_add',title:'VM telemetry'},
  {op:'vm_load',hex:readCount},{op:'vm_start'},{op:'vm_memory',offset:0,count:8}]));
assert.equal(pvmRead.status,'ok',JSON.stringify(pvmRead));
assert.equal(pvmRead.results[3].hex,'0200000001000000');
const writeCount = packageFor(Buffer.concat([Buffer.from([6,0,0,2,99,0,0,0,5,0,0,4,5]),Buffer.from('TODOcount'),Buffer.from([0])]));
assert.equal(dispatch(batch([{op:'vm_load',hex:writeCount},{op:'vm_start'}])).status,'command_failed');

const capacity = dispatch(batch([
  ...Array.from({length:7},(_,i)=>({op:'todo_add',title:'Task '+i})), {op:'todo_list'},
  {op:'todo_remove',id:1},{op:'todo_add',title:'New task'},{op:'todo_list'}
]));
assert.equal(capacity.status,'ok'); assert.equal(capacity.results[6].todo.status,'FULL');
assert.equal(capacity.results[7].todo.items.length,6); assert.equal(capacity.results[9].todo.id,7);
assert.equal(capacity.results[10].todo.items.length,6);

// Real network reply must not be manufactured by accepting a local TX.
const unavailable = dispatch(JSON.stringify({
  version:2,nodes:[1,2,3],links:[[1,2]],todo_admin:[[1,3]],
  commands:[tick(),remote({op:'todo_add',title:'Never delivered'}),tick(),reply,{op:'todo_cancel',node:1},list(3)]
}));
assert.equal(unavailable.status,'ok',JSON.stringify(unavailable));
assert.equal(unavailable.results[3].todo,null);
assert.deepEqual(unavailable.results[5].todo.items,[]);
const example = dispatch(fs.readFileSync(path.join(__dirname,'../examples/runtime/todo.json'),'utf8'));
assert.equal(example.status,'ok',JSON.stringify(example));
assert.equal(example.results[3].todo.id,1);
assert.deepEqual(example.results[6].todo.items,[{id:1,state:'PENDING',title:'Update firmware'}]);
console.log('PASS real WASM TODO mesh: two-hop authenticated ADD/LIST/SET/REMOVE, registry, isolation, bad frame, capacity and unreachable target');
