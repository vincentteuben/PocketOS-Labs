#!/usr/bin/env node
'use strict';
// Trusted host transport only. PocketOS itself contains no Node, WASI or libc.
const fs = require('node:fs');
const path = require('node:path');
const { performance } = require('node:perf_hooks');
const ROOT = path.resolve(__dirname, '..');
const CORE_PIN = 'fac3bce1d87224370fe5f2c042545f73f8de8db7';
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
  check(typeof v === 'string' && /^\/[A-Za-z0-9_./-]{0,58}$/.test(v), 'Invalid registry path');
  return Buffer.from(v);
}

// Translate strict typed requests into a fixed native ABI; never evaluate or
// execute request strings, load user-selected paths, or accept permissions.
function request(text) {
  check(typeof text === 'string' && Buffer.byteLength(text) <= MAX_REQUEST, 'Request exceeds 32 KiB');
  const value = JSON.parse(text);
  object(value, ['version', 'commands']);
  check(value.version === 1 && Array.isArray(value.commands) && value.commands.length >= 1 && value.commands.length <= 32, 'Expected version 1 and 1..32 commands');
  return value.commands.map((command) => {
    object(command, ['op'], ['path', 'prefix', 'id', 'hex', 'offset', 'count', 'type', 'x', 'y', 'dx', 'dy', 'duration_ms']);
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

function boot(bytes) {
  const start = performance.now();
  bytes ??= fs.readFileSync(binary);
  const module = new WebAssembly.Module(bytes);
  const imports = WebAssembly.Module.imports(module);
  const names = ['monotonic_us', 'utc_date', 'utc_seconds'];
  check(imports.length === names.length && imports.every(i => i.module === 'rod_host' && i.kind === 'function') &&
    imports.map(i => i.name).sort().join(',') === names.join(','), 'Unexpected WASM imports');
  const instance = new WebAssembly.Instance(module, {rod_host: {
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
  check(w.rod_init() === 1, 'PocketOS boot failed');
  const ready = performance.now();
  return {w, cold_boot_ms: ready - start, core_boot_ms: ready - coreStart, wasm_bytes: bytes.length};
}

function execute(commands, bytes) {
  const start = performance.now();
  const {w, cold_boot_ms, core_boot_ms, wasm_bytes} = boot(bytes);
  const results = [];
  let status = 'ok';
  let outputBytes = 0;
  for (const command of commands) {
    const at = performance.now();
    new Uint8Array(w.memory.buffer).set(command.data, w.rod_input());
    const ok = w.rod_exec(command.code, command.data.length, ...Array.from({length: 6}, (_, i) => command.args[i] ?? 0)) === 1;
    const text = Buffer.from(w.memory.buffer, w.rod_text(), w.rod_text_size()).toString('utf8');
    const data = Buffer.from(w.memory.buffer, w.rod_data(), w.rod_data_size()).toString('hex');
    outputBytes += Buffer.byteLength(text) + data.length;
    check(outputBytes <= 256 * 1024, 'Batch output exceeds 256 KiB');
    const row = {op: command.name, ok, elapsed_ms: performance.now() - at, text, hex: data};
    if (command.name === 'vm_call') row.abi_status = w.rod_abi();
    results.push(row);
    // Recoverable ABI failures are results, not interpreter faults. The caller
    // sees the exact ABI status; never silently equate it with success.
    if (!ok) { status = 'command_failed'; break; }
  }
  return {version: 1, status, core_commit: CORE_PIN, wasm_bytes, cold_boot_ms, core_boot_ms,
    wall_ms: performance.now() - start, results};
}

function main() {
  const [mode, input, output] = process.argv.slice(2);
  check(['--request', '--event'].includes(mode) && input && output, 'Usage: node tools/runtime_job.cjs --request request.json result.json (or --event)');
  let result;
  try {
    const raw = fs.readFileSync(input, 'utf8');
    check(Buffer.byteLength(raw) <= (mode === '--event' ? 1024 * 1024 : MAX_REQUEST), 'Input too large');
    const text = mode === '--event' ? githubRequest(JSON.parse(raw), process.env.GITHUB_ACTOR_ID) : raw;
    result = execute(request(text));
  } catch (error) {
    result = {version: 1, status: 'rejected_or_faulted', error: String(error.message).slice(0, 400), results: []};
  }
  fs.writeFileSync(output, JSON.stringify(result, null, 2) + '\n');
  console.log(`Runtime request: ${result.status}; cold boot: ${result.cold_boot_ms?.toFixed(2) ?? 'n/a'} ms`);
  // Result is still uploaded/reported for rejected requests.
  if (result.status !== 'ok') process.exitCode = 1;
}

if (require.main === module) {
  if (process.argv[2] === '--boot-probe') {
    const {cold_boot_ms, core_boot_ms, wasm_bytes} = boot();
    console.log(JSON.stringify({cold_boot_ms, core_boot_ms, wasm_bytes}));
  } else main();
}
module.exports = {request, githubRequest, authorizedIssue, boot, execute, CORE_PIN, OWNER_ID};
