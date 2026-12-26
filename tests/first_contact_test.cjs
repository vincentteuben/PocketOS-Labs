'use strict';
const assert = require('node:assert/strict');
const fs = require('node:fs');
const path = require('node:path');
const {ByteRadio, ContactNode, hello, challenge, packet, verifyHello, verifyChallenge, verifyResponse,
  verifyEvidence, wire, BROADCAST, CAPACITY} = require('../tools/first_contact.cjs');

const radio = new ByteRadio();
assert.equal(radio.rx(), -1);
assert.equal(radio.tx(-1), 0);
assert.equal(radio.tx(256), 0);
for (let i = 0; i < CAPACITY; ++i) assert.equal(radio.tx(i & 255), 1);
assert.equal(radio.tx(42), 0);
const bytes = radio.take();
assert.equal(bytes.length, CAPACITY);
radio.feed(bytes);
assert.throws(() => radio.feed(Buffer.from([1])));
for (let i = 0; i < CAPACITY; ++i) assert.equal(radio.rx(), i & 255);
assert.equal(radio.rx(), -1);
assert.throws(() => radio.feed(Buffer.alloc(CAPACITY + 1)));
assert.throws(() => radio.feed(Buffer.alloc(0)));
assert.throws(() => packet(Buffer.alloc(15)));
const a = 0xfedcba9876543210n, b = 0x123456789abcdef0n, nonce = Buffer.alloc(32, 0x7e);
const beacon = {source: a, destination: BROADCAST, payload: hello(a)};
assert.equal(verifyHello(beacon, b), a);
assert.throws(() => verifyHello(beacon, a));
assert.throws(() => verifyHello({...beacon, payload: hello(b)}, b));
assert.throws(() => verifyHello({...beacon, destination: b}, b));
const request = {source: b, destination: a, payload: challenge(2, a, b, nonce)};
assert.deepEqual(verifyChallenge(request, a), {local: b, nonce});
assert.throws(() => verifyChallenge(request, b));
const response = {source: a, destination: b, payload: challenge(3, a, b, nonce)};
verifyResponse(response, a, b, nonce);
assert.throws(() => verifyResponse({...response, source: b}, a, b, nonce));
assert.throws(() => verifyResponse(response, a, b, Buffer.alloc(32)));
const h = Buffer.from('hello'), q = Buffer.from('challenge'), r = Buffer.from('response');
const meta = {run:'1',attempt:'1',wasm_sha256:'same',core_commit:'core',neith_commit:'neith'};
const local = {...meta,host_boot_fingerprint:'a'.repeat(64),euid:'local',remote_euid:'remote',nonce:'test'};
const remote = {...meta,role:'remote',host_boot_fingerprint:'b'.repeat(64),euid:'remote',local_euid:'local',
  nonce:'test',status:'responded',wire:{hello:wire(h),challenge:wire(q),response:wire(r)}};
verifyEvidence(local,remote,h,q,r);
assert.throws(()=>verifyEvidence(local,{...remote,host_boot_fingerprint:local.host_boot_fingerprint},h,q,r));
assert.throws(()=>verifyEvidence(local,{...remote,attempt:'2'},h,q,r));
assert.throws(()=>verifyEvidence(local,{...remote,wasm_sha256:'other'},h,q,r));
assert.throws(()=>verifyEvidence(local,remote,h,q,Buffer.from('tampered')));
console.log('PASS first-contact transport bounds, mismatch, nonce, host separation and transcript checks');
if (process.argv.includes('--schema-only')) process.exit(0);

// In-process FAST regression. Cross-host proof is produced only by CI workers.
const wasm = fs.readFileSync(path.join(__dirname,'../build/runtime/PocketOS.wasm'));
const l = new ContactNode(wasm), t = new ContactNode(wasm);
const rawHello = t.sendHello();
assert.equal(verifyHello(l.receive(rawHello), l.euid), t.euid);
const rawChallenge = l.send(t.euid,challenge(2,t.euid,l.euid,nonce));
assert.deepEqual(verifyChallenge(t.receive(rawChallenge),t.euid),{local:l.euid,nonce});
const rawResponse = t.send(l.euid,challenge(3,t.euid,l.euid,nonce));
verifyResponse(l.receive(rawResponse),t.euid,l.euid,nonce);
assert.throws(()=>l.receive(rawResponse), /Invalid NEITH packet/); // replay rejected by real NEITH
console.log('PASS first-contact real WASM beacon, unicast challenge, reply and replay rejection (local regression)');
