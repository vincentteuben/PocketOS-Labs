'use strict';
// Transport-independent first-contact test. Only the pinned WASM can create
// or decode NEITH frames. The host moves bounded, opaque radio byte streams.
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const {randomBytes, createHash} = require('node:crypto');
const {performance} = require('node:perf_hooks');
const {boot, CORE_PIN, NEITH_PIN} = require('./runtime_job.cjs');
const {valid, format, words} = require('./euid.cjs');
const CAPACITY = 4096;
const BROADCAST = 0xffffffffffffffffn;
const MAGIC = Buffer.from('PFC1');
const digest = data => createHash('sha256').update(data).digest('hex');
const now = () => new Date().toISOString();
const sleep = ms => new Promise(resolve => setTimeout(resolve, ms));

function radioBytes(bytes) {
  assert.ok(Buffer.isBuffer(bytes) && bytes.length > 0 && bytes.length <= CAPACITY, 'Invalid radio transfer size');
  return bytes;
}

class ByteRadio {
  constructor() {
    this.incoming = Buffer.alloc(0);
    this.offset = 0;
    this.outgoing = [];
  }
  tx(byte) {
    if (!Number.isInteger(byte) || byte < 0 || byte > 255 || this.outgoing.length === CAPACITY) return 0;
    this.outgoing.push(byte);
    return 1;
  }
  rx() {
    return this.offset === this.incoming.length ? -1 : this.incoming[this.offset++];
  }
  feed(bytes) {
    assert.equal(this.offset, this.incoming.length, 'Previous radio batch not consumed');
    this.incoming = Buffer.from(radioBytes(bytes));
    this.offset = 0;
  }
  take() {
    const bytes = radioBytes(Buffer.from(this.outgoing));
    this.outgoing = [];
    return bytes;
  }
}

function address(value) {
  assert.ok(valid(value), 'Invalid EUID');
  const bytes = Buffer.alloc(8);
  bytes.writeBigUInt64BE(value);
  return bytes;
}
function hello(euid) {
  return Buffer.concat([MAGIC, Buffer.from([1]), address(euid)]);
}
function challenge(type, remote, local, nonce) {
  assert.ok(type === 2 || type === 3);
  assert.ok(Buffer.isBuffer(nonce) && nonce.length === 32);
  assert.notEqual(remote, local);
  return Buffer.concat([MAGIC, Buffer.from([type]), address(remote), address(local), nonce]);
}
function packet(bytes) {
  assert.ok(Buffer.isBuffer(bytes) && bytes.length >= 16 && bytes.length <= 240, 'Invalid NEITH packet');
  const source = bytes.readBigUInt64LE(0), destination = bytes.readBigUInt64LE(8);
  assert.ok(valid(source) && (valid(destination) || destination === BROADCAST), 'Invalid packet address');
  return {source, destination, payload: bytes.subarray(16)};
}
function verifyHello(p, local) {
  assert.equal(p.destination, BROADCAST, 'Beacon was not broadcast');
  assert.notEqual(p.source, local, 'Duplicate boot identity');
  assert.deepEqual(p.payload, hello(p.source), 'Beacon EUID does not match NEITH source');
  return p.source;
}
function verifyChallenge(p, remote) {
  assert.equal(p.destination, remote, 'Challenge sent to wrong node');
  const nonce = Buffer.from(p.payload.subarray(21));
  assert.deepEqual(p.payload, challenge(2, remote, p.source, nonce), 'Invalid challenge');
  return {local: p.source, nonce};
}
function verifyResponse(p, remote, local, nonce) {
  assert.equal(p.source, remote, 'Wrong responding EUID');
  assert.equal(p.destination, local, 'Response sent to wrong node');
  assert.deepEqual(p.payload, challenge(3, remote, local, nonce), 'Challenge response mismatch');
}

class ContactNode {
  constructor(bytes) {
    this.radio = new ByteRadio();
    this.ready = boot(bytes, this.radio);
    this.euid = this.ready.euid;
    this.w = this.ready.w;
    this.clock = 0;
    for (const key of ['/IDENTITY/euid', '/NEITH/address']) {
      const row = this.call(3, [], Buffer.from(key));
      assert.ok(row.text.includes(format(this.euid)), 'Registry EUID mismatch: ' + key);
    }
  }
  call(op, args = [], data = Buffer.alloc(0)) {
    assert.ok(data.length <= 768);
    const w = this.w;
    new Uint8Array(w.memory.buffer).set(data, w.rod_input());
    assert.equal(w.rod_exec(op, data.length, ...Array.from({length: 6}, (_, i) => args[i] ?? 0)), 1, 'WASM operation failed: ' + op);
    return {text: Buffer.from(new Uint8Array(w.memory.buffer, w.rod_text(), w.rod_text_size())).toString('utf8'),
      bytes: Buffer.from(new Uint8Array(w.memory.buffer, w.rod_data(), w.rod_data_size()))};
  }
  sendHello() {
    this.call(16, [], hello(this.euid));
    return this.radio.take();
  }
  send(destination, payload) {
    this.call(15, words(destination), payload);
    return this.radio.take();
  }
  receive(bytes) {
    this.radio.feed(bytes);
    // The pinned NEITH RX budget is bounded; allow up to four passes over
    // the 4096-byte transport. Never decode or rebuild a frame in JS.
    for (let i = 0; i < 4; ++i) {
      this.call(17, [++this.clock]);
      if (this.radio.offset === this.radio.incoming.length) break;
    }
    assert.equal(this.radio.offset, this.radio.incoming.length, 'Incomplete native radio consumption');
    return packet(this.call(18).bytes);
  }
  evidence(bytes) {
    const run = process.env.GITHUB_RUN_ID, attempt = process.env.GITHUB_RUN_ATTEMPT;
    assert.ok(/^\d+$/.test(run ?? '') && /^\d+$/.test(attempt ?? ''), 'Missing runner context');
    const bootId = fs.readFileSync('/proc/sys/kernel/random/boot_id', 'utf8').trim();
    assert.match(bootId, /^[0-9a-f-]{36}$/);
    return {run, attempt, runner: process.env.RUNNER_NAME ?? 'unknown',
      host_boot_fingerprint: digest([run, attempt, bootId].join(':')),
      core_commit: CORE_PIN, neith_commit: NEITH_PIN, wasm_sha256: digest(bytes),
      euid: format(this.euid), boot_ms: this.ready.cold_boot_ms, core_boot_ms: this.ready.core_boot_ms,
      booted_at: now()};
  }
}

function wire(bytes) {
  return {bytes: bytes.length, sha256: digest(bytes)};
}
function atomic(file, data) {
  const temp = file + '.tmp';
  fs.writeFileSync(temp, data);
  fs.renameSync(temp, file);
}
function json(file, data) {
  atomic(file, JSON.stringify(data, null, 2) + '\n');
}
async function waitFor(file, deadline, limit = CAPACITY) {
  while (performance.now() < deadline) {
    if (fs.existsSync(file)) {
      const stat = fs.statSync(file);
      assert.ok(stat.isFile() && stat.size > 0 && stat.size <= limit, 'Invalid mailbox file');
      return fs.readFileSync(file);
    }
    await sleep(100);
  }
  throw Error('Timed out waiting for ' + path.basename(file));
}
function verifyEvidence(local, remote, beacon, request, response) {
  assert.equal(remote.role, 'remote');
  assert.equal(remote.run, local.run);
  assert.equal(remote.attempt, local.attempt);
  assert.ok(/^[0-9a-f]{64}$/.test(remote.host_boot_fingerprint));
  assert.notEqual(remote.host_boot_fingerprint, local.host_boot_fingerprint, 'Both endpoints booted on the same host');
  assert.equal(remote.wasm_sha256, local.wasm_sha256, 'Different WASM binaries');
  assert.equal(remote.core_commit, local.core_commit);
  assert.equal(remote.neith_commit, local.neith_commit);
  assert.equal(remote.euid, local.remote_euid);
  assert.equal(remote.local_euid, local.euid);
  assert.equal(remote.nonce, local.nonce);
  assert.deepEqual(remote.wire, {hello: wire(beacon), challenge: wire(request), response: wire(response)});
  assert.equal(remote.status, 'responded');
}

async function worker(role, root, wasm) {
  assert.ok(role === 'local' || role === 'remote');
  assert.ok(process.env.GITHUB_ACTIONS === 'true', 'Cross-host worker requires the automatic CI environment');
  const input = name => path.join(root, 'in', name);
  const output = name => path.join(root, 'out', name);
  const deadline = performance.now() + 180000;
  const bytes = fs.readFileSync(wasm);
  const node = new ContactNode(bytes);
  const evidence = {...node.evidence(bytes), role};
  json(output('ready.json'), evidence);

  if (role === 'remote') {
    const beacon = node.sendHello();
    atomic(output('hello.bin'), beacon);
    const request = radioBytes(await waitFor(input('challenge.bin'), deadline));
    const {local, nonce} = verifyChallenge(node.receive(request), node.euid);
    const response = node.send(local, challenge(3, node.euid, local, nonce));
    json(output('evidence.json'), {...evidence, status: 'responded', local_euid: format(local),
      nonce: nonce.toString('hex'), wire: {hello: wire(beacon), challenge: wire(request), response: wire(response)}, responded_at: now()});
    // The evidence is complete before the response is announced to the shell.
    atomic(output('response.bin'), response);
  } else {
    const beacon = radioBytes(await waitFor(input('hello.bin'), deadline));
    const remote = verifyHello(node.receive(beacon), node.euid);
    const nonce = randomBytes(32);
    const start = performance.now();
    const request = node.send(remote, challenge(2, remote, node.euid, nonce));
    atomic(output('challenge.bin'), request);
    const response = radioBytes(await waitFor(input('response.bin'), deadline));
    verifyResponse(node.receive(response), remote, node.euid, nonce);
    const rtt = performance.now() - start;
    const local = {...evidence, status: 'verified', remote_euid: format(remote), nonce: nonce.toString('hex'),
      roundtrip_ms: rtt, contacted_at: now(),
      wire: {hello: wire(beacon), challenge: wire(request), response: wire(response)}};
    const remoteEvidence = JSON.parse((await waitFor(input('remote-evidence.json'), deadline, 16384)).toString());
    verifyEvidence(local, remoteEvidence, beacon, request, response);
    const proof = {status: 'FIRST_VIRTUAL_CONTACT', transport: 'GitHub Actions artifact relay (store-and-forward raw Radio bytes)',
      local, remote: remoteEvidence};
    json(output('proof.json'), proof);
    console.log(JSON.stringify(proof, null, 2));
  }
}

if (require.main === module) {
  const [role, root, wasm] = process.argv.slice(2);
  worker(role, root, wasm).catch(error => {
    console.error(error.stack || error.message);
    if (root) json(path.join(root, 'out', 'failed.json'), {error: error.message});
    process.exitCode = 1;
  });
}
module.exports = {ByteRadio, ContactNode, radioBytes, hello, challenge, packet, verifyHello, verifyChallenge, verifyResponse,
  verifyEvidence, wire, digest, BROADCAST, CAPACITY};
