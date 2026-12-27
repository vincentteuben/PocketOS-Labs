const assert = require("node:assert/strict");
const {webcrypto, createHash} = require("node:crypto");
const {CACHE, parseManifest, discover, load} = require("../web/iwad.js");

// Small synthetic bytes; FAST cache tests never require music/game data.
const data = Uint8Array.from([73,87,65,68, 0,0,0,0, 12,0,0,0, 1,2,3,4]);
const hash = createHash("sha256").update(data).digest("hex");
const config = {path: "demo/DOOM1.WAD", bytes: data.length, sha256: hash, version: "test"};
const base = "https://example.test/PocketOS-Labs/";
const manifestUrl = base + "default-iwad.json", wadUrl = base + config.path + "?sha256=" + hash;
assert.equal(parseManifest({path: "../DOOM1.WAD"}), null);
assert.equal(parseManifest({path: "https://evil.test/demo/DOOM1.WAD"}), null);
assert.equal(parseManifest({...config, bytes: 1}), null);
assert.equal(parseManifest({...config, sha256: "wrong"}), null);
assert.deepEqual(parseManifest({path: "demo/fixture.wad"}), {path: "demo/fixture.wad"});

(async () => {
    const entries = new Map(), requests = [];
    let offline = false, corrupt = false, removed = false;
    const cache = {
        match: async key => entries.get(key)?.clone(),
        put: async (key, response) => entries.set(key, response.clone()),
        delete: async key => entries.delete(key)
    };
    const env = {
        crypto: webcrypto,
        caches: {open: async name => {assert.equal(name,CACHE); return cache;}},
        fetch: async url => {
            requests.push(url);
            if (offline) throw Error("offline");
            if (url === manifestUrl) return removed ? new Response("",{status:404}) :
                new Response(JSON.stringify(config));
            if (url === wadUrl) return new Response(corrupt ? new Uint8Array(data.length) : data);
            if (url === base + "demo/fixture.wad") return new Response(data);
            throw Error("Unexpected URL " + url);
        }
    };
    const discovered = await discover(base,env);
    assert.deepEqual(discovered,config);
    const first = await load(discovered,base,env);
    assert.equal(first.cached,true);
    assert.equal(first.source,"network");
    assert.deepEqual(new Uint8Array(await first.blob.arrayBuffer()),data);
    assert(entries.has(wadUrl) && entries.has(manifestUrl));

    offline = true;
    const fallback = await discover(base,env);
    assert.deepEqual(fallback,config);
    const second = await load(fallback,base,env);
    assert.equal(second.source,"cache");
    assert.equal(requests.filter(url => url === wadUrl).length,1);
    offline = false;
    entries.set(wadUrl,new Response(new Uint8Array(data.length)));
    const repaired = await load(config,base,env);
    assert.equal(repaired.source,"network");
    assert.equal(requests.filter(url => url === wadUrl).length,2);
    entries.delete(wadUrl);
    corrupt = true;
    await assert.rejects(load(config,base,env), /checksum/);
    assert(!entries.has(wadUrl));
    corrupt = false;

    const denied = {...env, caches:{open:async()=>{throw Error("denied")}}};
    const playable = await load(config,base,denied);
    assert.equal(playable.cached,false);
    assert.equal(playable.blob.size,data.length);
    const quota = {...env,caches:{open:async()=>({...cache,put:async()=>{throw Error("quota")}})}};
    assert.equal((await load(config,base,quota)).cached,false);

    const before = entries.size;
    const legacy = await load({path:"demo/fixture.wad"},base,env);
    assert.equal(legacy.cached,false);
    assert.equal(entries.size,before);
    removed = true;
    assert.equal(await discover(base,env),null);
    console.log("IWAD cache FAST: pinned hash, one download, reload, corruption repair, quota fallback, legacy and offline PASS");
})().catch(error => {console.error(error); process.exitCode = 1;});
