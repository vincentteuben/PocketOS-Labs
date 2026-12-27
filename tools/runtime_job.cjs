#!/usr/bin/env node
'use strict';
// Trusted host transport only. PocketOS itself contains no Node, WASI or libc.
const fs = require('node:fs');
const {randomBytes} = require('node:crypto');
const path = require('node:path');
const { performance } = require('node:perf_hooks');
const {VirtualRadio, CAPACITY} = require('./virtual_radio.cjs');
const {allocateEuid, format, words} = require('./euid.cjs');
const {withRegistryStore} = require('./registry_store.cjs');
const ROOT = path.resolve(__dirname, '..');
const CORE_PIN = 'fac3bce1d87224370fe5f2c042545f73f8de8db7';
const NEITH_PIN = '96804988a99f1d42095b894b96d19485ffdf7cf1';
const OWNER_ID = 1383650;
const MAX_REQUEST = 32768;
const PREFIX = '[PocketOS Run]';
const binary = path.join(ROOT, 'build/runtime/PocketOS.wasm');

function check(condition, message) {
  if (!condition) throw new Error(message);
}
function object(value, required, optional = []) {
  check(value !== null && typeof value === 'object' && !Array.isArray(value), 'Expected an object');
  for (const key of required) check(Object.hasOwn(value, key), `Missing field: ${key}`);
  for (const key of Object.keys(value)) check(required.includes(key) || optional.includes(key), `Unexpected field: ${key}`);
}
function integer(v, low, high, name) {
  check(Number.isSafeInteger(v) && v >= low && v <= high, `Invalid ${name}`);
  return v;
}
function hex(v, max, empty = true) {
  check(typeof v === 'string' && v.length <= max * 2 && v.length % 2 === 0 && /^[0-9a-f]*$/i.test(v) && (empty || v.length), 'Invalid hex payload');
  return Buffer.from(v, 'hex');
}
function registryPath(v) {
  check(typeof v === 'string' && /^\/[A-Za-z0-9_./-]{0,94}$/.test(v) &&
    (v.length <= 59 || /^\/(volatile|persistent)(\/|$)/.test(v)), 'Invalid registry path');
  return Buffer.from(v);
}

const TODO_ACTIONS = {todo_add:1, todo_list:2, todo_set:3, todo_remove:4};
const TODO_STATES = ['PENDING', 'RUNNING', 'DONE', 'FAILED'];
const TODO_STATUS = ['OK', 'INVALID', 'FULL', 'MISSING', 'EXHAUSTED'];

function todoCommand(c) {
  const name = c.op;
  check(Object.hasOwn(TODO_ACTIONS, name), 'Invalid TODO operation');
  const action = TODO_ACTIONS[name];
  let data = Buffer.alloc(0);
  if (name === 'todo_add') {
    object(c, ['op', 'title']);
    check(typeof c.title === 'string' && c.title.length >= 1 && c.title.length <= 24 && !/[^\x20-\x7e]/.test(c.title) && c.title.trim().length, 'TODO title must be 1..24 printable ASCII bytes');
    data = Buffer.from(c.title);
  } else if (name === 'todo_list') object(c, ['op']);
  else {
    object(c, name === 'todo_set' ? ['op','id','state'] : ['op','id']);
    data = Buffer.alloc(name === 'todo_set' ? 5 : 4);
    data.writeUInt32LE(integer(c.id, 1, 0xffffffff, 'TODO ID'));
    if (name === 'todo_set') {
      check(TODO_STATES.includes(c.state), 'Invalid TODO state');
      data[4] = TODO_STATES.indexOf(c.state);
    }
  }
  return native(name, 21, [action], data);
}

function todoResult(action, data) {
  check(data.length >= 1 && data[0] < TODO_STATUS.length, 'Invalid TODO result');
  const result = {status:TODO_STATUS[data[0]]};
  if (data[0] !== 0) { check(data.length === 1, 'Invalid TODO error'); return result; }
  if (action === 1) {
    check(data.length === 5, 'Invalid TODO ADD result');
    result.id = data.readUInt32LE(1);
  } else if (action === 2) {
    result.items = [];
    for (let at=1; at<data.length;) {
      check(at+6 <= data.length, 'Incomplete TODO record');
      const len = data[at+5], state = TODO_STATES[data[at+4]];
      check(len >= 1 && len <= 24 && at+6+len <= data.length && state && result.items.length < 6, 'Invalid TODO record');
      result.items.push({id:data.readUInt32LE(at), state, title:data.subarray(at+6,at+6+len).toString('ascii')});
      at += 6+len;
    }
  } else check(data.length === 1 && (action === 3 || action === 4), 'Invalid TODO result action');
  return result;
}

// Translate strict typed requests into a fixed native ABI; never evaluate or
// execute request strings, load user-selected paths, or accept permissions.
function request(text, localRegistry = false) {
  check(typeof text === 'string' && Buffer.byteLength(text) <= MAX_REQUEST, 'Request exceeds 32 KiB');
  const value = JSON.parse(text);
  object(value, ['version', 'commands']);
  check(value.version === 1 && Array.isArray(value.commands) && value.commands.length >= 1 && value.commands.length <= 32, 'Expected version 1 and 1..32 commands');
  return value.commands.map((command) => {
    if (command && Object.hasOwn(TODO_ACTIONS, command.op)) return todoCommand(command);
    object(command, ['op'], ['path', 'prefix', 'id', 'hex', 'offset', 'count', 'type', 'x', 'y', 'dx', 'dy', 'duration_ms', 'value']);
    const name = command.op;
    switch (name) {
      case 'version': case 'core_status': case 'vm_status': case 'vm_start': case 'vm_tick': case 'vm_stop': case 'vm_output': {
        object(command, ['op']);
        const codes = {version: 0, core_status: 1, vm_status: 4, vm_start: 7, vm_tick: 8, vm_stop: 9, vm_output: 13};
        return {name, code: codes[name], data: Buffer.alloc(0), args: []};
      }
      case 'registry_list':
        object(command, ['op'], ['prefix']);
        return {name, code: 2, data: registryPath(command.prefix ?? '/'), args: []};
      case 'registry_get':
        object(command, ['op', 'path']);
        return {name, code: 3, data: registryPath(command.path), args: []};
      case 'registry_set': {
        check(localRegistry, 'Persistent registry requires a trusted local backend');
        object(command, ['op', 'path', 'value']);
        const key = command.path, v = command.value;
        let encoded;
        if (key === '/persistent/IDENTITY/theme') {
          check(v === 'LIGHT' || v === 'DARK', 'Invalid theme'); encoded = v === 'DARK' ? 1 : 0;
        } else if (key === '/persistent/SYSINFO/target_fps') encoded = integer(v, 10, 60, 'target FPS');
        else if (key === '/persistent/SYSINFO/animations') {
          check(typeof v === 'boolean', 'Invalid animations'); encoded = v ? 1 : 0;
        } else throw Error('Unknown or read-only persistent key');
        return native(name, 26, [encoded], registryPath(key));
      }
      case 'vm_call':
        object(command, ['op', 'id'], ['hex']);
        return {name, code: 5, data: hex(command.hex ?? '', 128), args: [integer(command.id, 1, 87, 'Contract ID')]};
      case 'vm_load':
        object(command, ['op', 'hex']);
        return {name, code: 6, data: hex(command.hex, 768, false), args: []};
      case 'vm_event':
        object(command, ['op', 'type', 'x', 'y'], ['dx', 'dy', 'duration_ms']);
        return {name, code: 10, data: Buffer.alloc(0), args: [integer(command.type, 0, 19, 'event type'),
          integer(command.x, -32768, 32767, 'x'), integer(command.y, -32768, 32767, 'y'),
          integer(command.dx ?? 0, -32768, 32767, 'dx'), integer(command.dy ?? 0, -32768, 32767, 'dy'),
          integer(command.duration_ms ?? 0, 0, 2147483647, 'duration_ms')]};
      case 'vm_memory': {
        object(command, ['op', 'offset', 'count']);
        const offset = integer(command.offset, 0, 512, 'offset');
        const count = integer(command.count, 0, 512 - offset, 'count');
        return {name, code: 11, data: Buffer.alloc(0), args: [offset, count]};
      }
      case 'vm_input':
        object(command, ['op', 'hex']);
        return {name, code: 12, data: hex(command.hex, 512), args: []};
      default: throw new Error('Unsupported operation');
    }
  });
}

function authorizedIssue(event) {
  return event.action === 'opened' && event.issue?.user?.id === OWNER_ID && event.sender?.id === OWNER_ID &&
    typeof event.issue.title === 'string' && event.issue.title.startsWith(PREFIX) &&
    Number.isSafeInteger(event.issue.number) && event.issue.number > 0;
}

function githubRequest(event, actorId) {
  if (event.issue) {
    check(authorizedIssue(event), 'Unauthorized remote request');
    return event.issue.body;
  }
  check(actorId === String(OWNER_ID), 'Unauthorized workflow dispatch');
  return event.inputs?.request;
}

function boot(bytes, radio, snapshot = null) {
  const start = performance.now();
  bytes ??= fs.readFileSync(binary);
  const module = new WebAssembly.Module(bytes);
  const imports = WebAssembly.Module.imports(module);
  const names = ['monotonic_us', 'radio_rx', 'radio_tx', 'utc_date', 'utc_seconds'];
  check(imports.length === names.length && imports.every(i => i.module === 'rod_host' && i.kind === 'function') &&
    imports.map(i => i.name).sort().join(',') === names.join(','), 'Unexpected WASM imports');
  const instance = new WebAssembly.Instance(module, {rod_host: {
    radio_tx: byte => radio ? radio.tx(byte) : 0,
    radio_rx: () => radio ? radio.rx() : -1,
    monotonic_us: () => process.hrtime.bigint() / 1000n,
    utc_seconds: () => BigInt(Math.floor(Date.now() / 1000)),
    utc_date: seconds => {
      const date = new Date(Number(seconds) * 1000);
      return date.getUTCFullYear() * 10000 + (date.getUTCMonth() + 1) * 100 + date.getUTCDate();
    },
  }});
  const w = instance.exports;
  w.__wasm_call_ctors();
  const coreStart = performance.now();
  const euid = allocateEuid();
  check(w.rod_init(euid) === 1, 'PocketOS boot failed');
  if (snapshot !== null) {
    check(Buffer.isBuffer(snapshot) && snapshot.length === 12, 'Invalid registry snapshot size');
    check(invoke(w, native('registry_restore', 28, [], snapshot)).ok, 'Registry restore rejected');
  }
  const ready = performance.now();
  return {w, euid, cold_boot_ms: ready - start, core_boot_ms: ready - coreStart, wasm_bytes: bytes.length};
}

function invoke(w, command) {
  const at = performance.now();
  new Uint8Array(w.memory.buffer).set(command.data, w.rod_input());
  const ok = w.rod_exec(command.code, command.data.length, ...Array.from({length: 6}, (_, i) => command.args[i] ?? 0)) === 1;
  const text = Buffer.from(w.memory.buffer, w.rod_text(), w.rod_text_size()).toString('utf8');
  const data = Buffer.from(w.memory.buffer, w.rod_data(), w.rod_data_size()).toString('hex');
  const row = {op: command.name, ok, elapsed_ms: performance.now() - at, text, hex: data};
  if (command.name === 'vm_call') row.abi_status = w.rod_abi();
  if (ok && command.code === 21) row.todo = todoResult(command.args[0], Buffer.from(data, 'hex'));
  if (ok && command.code === 24) {
    const reply = Buffer.from(data, 'hex');
    row.todo = reply.length ? {from:format(reply.readBigUInt64LE(0)), action:reply[8],
      ...todoResult(reply[8], reply.subarray(9))} : null;
  }
  return row;
}

function native(name, code, args = [], data = Buffer.alloc(0)) {
  return {name, code, data, args};
}

// Version 2 is an explicitly isolated network laboratory. Version 1 is unchanged.
function meshRequest(text) {
  check(typeof text === 'string' && Buffer.byteLength(text) <= MAX_REQUEST, 'Request exceeds 32 KiB');
  const value = JSON.parse(text);
  object(value, ['version', 'nodes', 'commands'], ['links','todo_admin']);
  check(value.version === 2, 'Expected version 2');
  check(Array.isArray(value.nodes) && value.nodes.length >= 1 && value.nodes.length <= 8, 'Expected 1..8 nodes');
  const nodes = value.nodes.map(id => integer(id, 1, 0xffffffff, 'node label'));
  const known = new Set(nodes);
  check(known.size === nodes.length, 'Duplicate node label');
  const todoAdmin = Object.hasOwn(value, 'todo_admin') ? value.todo_admin : [];
  check(Array.isArray(todoAdmin) && todoAdmin.length <= 28, 'Invalid TODO admin pairs');
  const peers = new Set();
  for (const pair of todoAdmin) {
    check(Array.isArray(pair) && pair.length === 2 && known.has(pair[0]) && known.has(pair[1]) && pair[0] !== pair[1], 'Invalid TODO admin pair');
    const key = [...pair].sort((a,b)=>a-b).join(':');
    check(!peers.has(key), 'Duplicate TODO pair'); peers.add(key);
  }
  const complete = nodes.flatMap((a, i) => nodes.slice(i + 1).map(b => [a,b]));
  const links = Object.hasOwn(value, 'links') ? value.links : complete;
  check(Array.isArray(links) && links.length <= 28, 'Expected at most 28 links');
  const edges = new Set();
  for (const link of links) {
    check(Array.isArray(link) && link.length === 2 && known.has(link[0]) && known.has(link[1]) && link[0] !== link[1], 'Invalid link');
    const key = [...link].sort((a,b) => a-b).join(':');
    check(!edges.has(key), 'Duplicate link');
    edges.add(key);
  }
  check(Array.isArray(value.commands) && value.commands.length >= 1 && value.commands.length <= 64, 'Expected 1..64 commands');
  let rounds = 0;
  const commands = value.commands.map(c => {
    check(c && typeof c === 'object' && !Array.isArray(c), 'Expected command object');
    if (c.op === 'mesh_tick') {
      object(c, ['op'], ['rounds', 'step_ms']);
      const count = integer(c.rounds ?? 1, 1, 16, 'tick rounds');
      rounds += count;
      check(rounds <= 256, 'Too many tick rounds');
      return {name: c.op, rounds: count, step: integer(c.step_ms ?? 1, 1, 1000, 'tick step')};
    }
    if (c.op === 'radio_stats') {
      object(c, ['op']);
      return {name: c.op};
    }
    check(known.has(c.node), 'Unknown node');
    if (c.op === 'todo_remote') {
      object(c, ['op','node','to','command']);
      check(known.has(c.to) && todoAdmin.some(([controller,target]) => controller === c.node && target === c.to), 'Unprovisioned TODO controller');
      const command = todoCommand(c.command);
      return {...native(c.op, 23, [c.to, command.args[0]], command.data), node:c.node};
    }
    if (c.op === 'todo_reply' || c.op === 'todo_cancel') {
      object(c, ['op','node']);
      return {...native(c.op, c.op === 'todo_reply' ? 24 : 25), node:c.node};
    }
    if (c.op === 'neith_unicast') {
      object(c, ['op', 'node', 'to', 'hex']);
      check(known.has(c.to), 'Unknown destination');
      return {...native(c.op, 15, [c.to], hex(c.hex, 224)), node: c.node};
    }
    if (c.op === 'neith_broadcast') {
      object(c, ['op', 'node', 'hex']);
      return {...native(c.op, 16, [], hex(c.hex, 224)), node: c.node};
    }
    if (c.op === 'neith_send_vm_output') {
      object(c, ['op', 'node', 'to']);
      check(known.has(c.to), 'Unknown destination');
      return {...native(c.op, 19, [c.to]), node: c.node};
    }
    if (c.op === 'neith_receive' || c.op === 'neith_receive_vm_input') {
      object(c, ['op', 'node']);
      return {...native(c.op, c.op === 'neith_receive' ? 18 : 20), node: c.node};
    }
    const {node, ...existing} = c;
    return {...request(JSON.stringify({version: 1, commands: [existing]}))[0], node};
  });
  return {nodes, links, commands, todoAdmin};
}

function executeMesh({nodes, links, commands, todoAdmin = []}, bytes) {
  const start = performance.now();
  bytes ??= fs.readFileSync(binary);
  const bus = new VirtualRadio(nodes, links);
  const instances = new Map(), addresses = new Map(), labels = new Map(), boots = [];
  let now = 0;
  for (const id of nodes) {
    const {w, euid, cold_boot_ms, core_boot_ms} = boot(bytes, bus.endpoint(id));
    instances.set(id, w);
    addresses.set(id, euid);
    labels.set(euid, id);
    boots.push({node: id, euid: format(euid), cold_boot_ms, core_boot_ms});
  }
  // Keys are generated only within the trusted isolated host, never in requests or reports.
  for (const [controller,target] of todoAdmin) {
    const key = randomBytes(16);
    try {
      for (const [node,peer,role] of [[controller,target,1],[target,controller,0]]) {
        const w = instances.get(node);
        new Uint8Array(w.memory.buffer).set(key,w.rod_input());
        check(w.rod_exec(22,16,...words(addresses.get(peer)),role,0,0,0) === 1,'TODO pairing failed');
      }
    } finally { key.fill(0); }
  }
  const cold_boot_ms = performance.now() - start;
  const results = [];
  let status = 'ok', outputBytes = 0;
  for (const command of commands) {
    const at = performance.now();
    let row;
    if (command.name === 'mesh_tick') {
      for (let i = 0; i < command.rounds; ++i) {
        now += command.step;
        for (const w of instances.values()) check(invoke(w, native('neith_update', 17, [now])).ok, 'NEITH update failed');
      }
      row = {op: command.name, ok: true, now_ms: now, rounds: command.rounds, elapsed_ms: performance.now() - at};
    } else if (command.name === 'radio_stats') {
      row = {op: command.name, ok: true, radio: bus.stats(), elapsed_ms: performance.now() - at};
    } else {
      // Request node IDs remain local topology labels. The actual native
      // destination consists of both 32-bit words of its allocated boot EUID.
      const nativeCommand = [15, 19, 23].includes(command.code) ?
        {...command, args: [...words(addresses.get(command.args[0])), ...command.args.slice(1)]} : command;
      row = {...invoke(instances.get(command.node), nativeCommand), node: command.node};
      if (['neith_receive', 'neith_receive_vm_input'].includes(command.name) && row.ok) {
        const data = Buffer.from(row.hex, 'hex');
        check(data.length === 0 || (data.length >= 16 && data.length <= 240), 'Invalid packet result');
        if (!data.length) row.packet = null;
        else {
          const destination = data.readBigUInt64LE(8), source = data.readBigUInt64LE(0);
          const broadcast = destination === 0xffffffffffffffffn;
          check(labels.has(source) && (broadcast || labels.has(destination)), 'Unknown packet EUID');
          row.packet = {source: labels.get(source), destination: broadcast ? 'broadcast' : labels.get(destination),
            source_euid: format(source), destination_euid: broadcast ? 'FF:FF:FF:FF:FF:FF:FF:FF' : format(destination),
            hex: data.subarray(16).toString('hex')};
        }
        delete row.hex;
      }
    }
    outputBytes += Buffer.byteLength(JSON.stringify(row));
    check(outputBytes <= 256 * 1024, 'Batch output exceeds 256 KiB');
    results.push(row);
    if (!row.ok) { status = 'command_failed'; break; }
  }
  return {version: 2, status, core_commit: CORE_PIN, neith_commit: NEITH_PIN, neith_profile: 'isolated-legacy',
    wasm_bytes: bytes.length, nodes: boots, links, radio_capacity_bytes: CAPACITY, cold_boot_ms,
    wall_ms: performance.now() - start, virtual_ms: now, radio: bus.stats(), results};
}

function dispatch(text) {
  check(typeof text === 'string' && Buffer.byteLength(text) <= MAX_REQUEST, 'Request exceeds 32 KiB');
  return JSON.parse(text)?.version === 2 ? executeMesh(meshRequest(text)) : execute(request(text));
}

function execute(commands, bytes, store = null) {
  const start = performance.now();
  const {w, euid, cold_boot_ms, core_boot_ms, wasm_bytes} = boot(bytes, undefined, store?.state ?? null);
  const results = [];
  let status = 'ok';
  let outputBytes = 0;
  for (const command of commands) {
    check(command.code !== 26 || store, 'Persistent registry requires a trusted local backend');
    const row = invoke(w, command);
    if (row.ok && command.code === 26) {
      const snapshot = invoke(w, native('registry_snapshot', 27));
      check(snapshot.ok, 'Native registry snapshot failed');
      store.save(Buffer.from(snapshot.hex, 'hex'));
    }
    outputBytes += Buffer.byteLength(row.text) + row.hex.length;
    check(outputBytes <= 256 * 1024, 'Batch output exceeds 256 KiB');
    results.push(row);
    // Recoverable ABI failures are results, not interpreter faults. The caller
    // sees the exact ABI status; never silently equate it with success.
    if (!row.ok) { status = 'command_failed'; break; }
  }
  return {version: 1, status, core_commit: CORE_PIN, euid: format(euid), wasm_bytes, cold_boot_ms, core_boot_ms,
    wall_ms: performance.now() - start, results};
}

function main() {
  const [mode, input, output, flag, state, ...extra] = process.argv.slice(2);
  check(['--request', '--event'].includes(mode) && input && output && !extra.length &&
    ((!flag && !state) || (mode === '--request' && flag === '--registry-state' && state)),
    'Usage: node tools/runtime_job.cjs --request request.json result.json [--registry-state node.prg] (or --event)');
  if (state) {
    const file = path.resolve(state);
    check(![path.resolve(input), path.resolve(output)].some(p => p === file || p === file + '.lock'), 'Registry state must be separate from request/result');
  }
  let result, version = 1;
  try {
    const raw = fs.readFileSync(input, 'utf8');
    check(Buffer.byteLength(raw) <= (mode === '--event' ? 1024 * 1024 : MAX_REQUEST), 'Input too large');
    const text = mode === '--event' ? githubRequest(JSON.parse(raw), process.env.GITHUB_ACTOR_ID) : raw;
    check(typeof text === 'string' && Buffer.byteLength(text) <= MAX_REQUEST, 'Request exceeds 32 KiB');
    if (JSON.parse(text)?.version === 2) version = 2;
    if (state) {
      check(version === 1, 'Persistent storage is local single-node only');
      const commands = request(text, true);
      result = withRegistryStore(state, store => execute(commands, undefined, store));
    } else result = dispatch(text);
  } catch (error) {
    result = {version, status: 'rejected_or_faulted', error: String(error.message).slice(0, 400), results: []};
  }
  fs.writeFileSync(output, JSON.stringify(result, null, 2) + '\n');
  console.log(`Runtime request: ${result.status}; cold boot: ${result.cold_boot_ms?.toFixed(2) ?? 'n/a'} ms`);
  // Result is still uploaded/reported for rejected requests.
  if (result.status !== 'ok') process.exitCode = 1;
}

if (require.main === module) {
  if (process.argv[2] === '--boot-probe') {
    const {euid, cold_boot_ms, core_boot_ms, wasm_bytes} = boot();
    console.log(JSON.stringify({euid: format(euid), cold_boot_ms, core_boot_ms, wasm_bytes}));
  } else main();
}
module.exports = {request, githubRequest, authorizedIssue, boot, execute, CORE_PIN, OWNER_ID, meshRequest, executeMesh, dispatch, NEITH_PIN};
