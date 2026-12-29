// Engine-only controller FAST: no original music, levels or game data.
const assert = require("node:assert/strict");
const fs = require("node:fs");
const vm = require("node:vm");
const path = require("node:path");
const source = fs.readFileSync(path.join(__dirname, "../../web/allinone/doom_wolf.js"), "utf8");
const calls = [];
let resolveStep;
const memory = new Uint16Array(320 * 200 + 1);
memory.fill(0x5678, 1);
const engine = {
    FS: {writeFile(name, bytes) { calls.push(["wad", name, bytes.length]); }},
    HEAPU16: memory,
    _arcade_foreground(v) { calls.push(["foreground", v]); },
    _arcade_key(key, down) { calls.push(["key", key, down]); },
    _arcade_done: () => 0,
    _arcade_pixels: () => 2,
    ccall(name) {
        calls.push([name]);
        if (name === "arcade_start") return Promise.resolve(1);
        assert.equal(name, "arcade_step");
        return new Promise(resolve => { resolveStep = resolve; });
    }
};
class FakeAudio {
    setGameForeground(v) { calls.push(["audio", v]); }
    setSystemVolume(v) { calls.push(["volume", v]); }
}
const scripts = [];
const document = {
    currentScript: {src: "https://example.test/labs/allinone/doom_wolf.js"},
    createElement() { return {}; },
    head: {appendChild(tag) { scripts.push(tag.src); queueMicrotask(() => tag.onload()); }}
};
const sandbox = {document, URL, ArrayBuffer, Uint8Array, Uint16Array, DataView, Map, Set, console, setTimeout, clearTimeout,
    LabAudio: FakeAudio, createAllInOneDoom: async () => engine};
sandbox.window = sandbox;
vm.runInNewContext(source, sandbox);

async function run() {
    // Simulate the iPad native file dialog losing page visibility, then
    // delivering change while the foreground is zero but the Core is on DOOM.
    const selection=new sandbox.AllInOneClassic.FileSelection(),chosen={name:"DOOM.WAD"};
    selection.request(1,"Choose IWAD");selection.open(1);
    assert.equal(selection.message(1),"Choose IWAD");
    assert.equal(selection.capture(chosen,1),1);
    assert.equal(selection.message(1),undefined);
    assert.equal(selection.has(1),true);
    assert.equal(selection.take(1),chosen);
    assert.equal(selection.take(1),undefined);
    selection.request(1,"Invalid IWAD");selection.open(1);
    assert.equal(selection.capture(chosen,2),0,"late event for different Core app is ignored");
    assert.equal(selection.message(1),"Invalid IWAD");
    assert.equal(selection.capture(chosen,1),1,"same file can be selected again");
    assert.equal(selection.take(1),chosen);
    selection.request(1,"Choose IWAD");selection.open(1);selection.cancel();
    assert.equal(selection.capture(chosen,1),0,"explicit HOME/PULSE invalidates the old picker");
    // Synthetic container only, one zero-length lump; fake engine never reads game content.
    const wad = new Uint8Array(28), view = new DataView(wad.buffer);
    wad.set([73, 87, 65, 68]); view.setUint32(4, 1, true); view.setUint32(8, 12, true);
    const file = {size: wad.length, arrayBuffer: async () => wad.buffer};
    await assert.rejects(() => sandbox.AllInOneClassic.create("DOOM", null), /IWAD/);
    await assert.rejects(() => sandbox.AllInOneClassic.create("WOLF3D", null), /1wolf14/);
    assert.deepEqual(scripts, []);
    await assert.rejects(() => sandbox.AllInOneClassic.create("DOOM",{size:28,arrayBuffer:async()=>new ArrayBuffer(12)}),/lokale bestand/);
    const player = await sandbox.AllInOneClassic.create("DOOM", file);
    assert.equal(player.width, 320);
    assert.equal(player.height, 200);
    assert.deepEqual(scripts, ["https://example.test/labs/allinone/engines/doom.js"]);
    await player.step();
    assert.ok(!calls.some(c => c[0] === "arcade_start"));
    player.resume(); player.key("KeyW", true);
    const pending = player.step();
    await new Promise(setImmediate);
    assert.ok(resolveStep);
    player.pause();
    // No unsafe reentry into Asyncify while a step is suspended.
    assert.ok(!calls.some(c => c[0] === "foreground" && c[1] === 0));
    resolveStep(); await pending;
    assert.equal(player.pixels()[0], 0x5678);
    assert.ok(calls.some(c => c[0] === "foreground" && c[1] === 0));
    assert.ok(calls.some(c => c[0] === "key" && c[1] === 0 && c[2] === 0));
    const count = calls.filter(c => c[0] === "arcade_step").length;
    await player.step();
    assert.equal(calls.filter(c => c[0] === "arcade_step").length, count);
    player.resume();
    const second = player.step(); resolveStep(); await second;
    assert.equal(calls.filter(c => c[0] === "arcade_start").length, 1);
    assert.equal(player.failed(), false);

    // Exercise only the record/checksum control flow. This padded synthetic
    // container contains no actual WAD lumps; the digest function is mocked.
    const cacheBytes = 4196020, cacheSha = "bb449c7480e9a02a62012d041406e8e43daa51caa0650646d1307d8650b8f837";
    const cacheData = new Uint8Array(cacheBytes);
    cacheData.set(wad);
    const record = {manifest: {path: "demo/DOOM1.WAD", bytes: cacheBytes, sha256: cacheSha}, data: cacheData.buffer};
    let digestMatches = false, hashes = 0;
    sandbox.crypto = {subtle: {digest: async (method, bytes) => {
        assert.equal(method, "SHA-256"); assert.equal(bytes.byteLength, cacheBytes); ++hashes;
        return digestMatches ? Uint8Array.from(Buffer.from(cacheSha, "hex")).buffer : new ArrayBuffer(32);
    }}};
    sandbox.indexedDB = {open(name, version) {
        assert.equal(name, "pocketos-labs-doom-iwad-v1"); assert.equal(version, 1);
        const request = {result: {close() {}, transaction(store, mode) {
            assert.equal(store, "iwads"); assert.equal(mode, "readonly");
            const tx = {objectStore(storeName) {
                assert.equal(storeName, "iwads");
                return {get(key) {
                    assert.equal(key, "https://example.test/labs/default-iwad.json");
                    const read = {result: record}; queueMicrotask(() => tx.oncomplete()); return read;
                }};
            }};
            return tx;
        }}};
        queueMicrotask(() => request.onsuccess());
        return request;
    }};
    record.data = new ArrayBuffer(12);
    await assert.rejects(() => sandbox.AllInOneClassic.create("DOOM", null), /lokale DOOM IWAD/);
    assert.equal(hashes, 0);
    record.data = cacheData.buffer;
    await assert.rejects(() => sandbox.AllInOneClassic.create("DOOM", null), /checksum/);
    assert.equal(hashes, 1);
    digestMatches = true;
    const cached = await sandbox.AllInOneClassic.create("DOOM", null);
    assert.equal(cached.width, 320);
    assert.equal(hashes, 2);
    assert.ok(calls.some(c => c[0] === "wad" && c[2] === cacheBytes));
    assert.deepEqual(scripts, ["https://example.test/labs/allinone/engines/doom.js"]);
    console.log("ALL IN ONE classic FAST: PASS (local cache checksum/length gate, startup once, pause/resume, RGB565, no game data)");
}
run().catch(error => { console.error(error); process.exitCode = 1; });
