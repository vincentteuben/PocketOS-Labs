// Real engine-only module smoke: no game content, levels or music required.
"use strict";
const assert = require("node:assert/strict"), fs = require("node:fs"), path = require("node:path"), http = require("node:http"), vm = require("node:vm");
const root = path.resolve(__dirname, "../../build/allinone/web/engines");
const assets = new Set(["doom.js", "doom.wasm", "wolf.js", "wolf.wasm"]);
const server = http.createServer((req, res) => {
    const name = new URL(req.url, "http://localhost").pathname.slice(1);
    if (!name) return res.writeHead(200, {"Content-Type":"text/html"}).end('<!doctype html><script src="doom.js"></script><script src="wolf.js"></script>');
    if (!assets.has(name)) return res.writeHead(404).end();
    res.writeHead(200, {"Content-Type": name.endsWith(".wasm") ? "application/wasm" : "text/javascript"});
    res.end(fs.readFileSync(path.join(root, name)));
});

// Keep this independent of Node so Playwright can serialize it into WebKit.
function inspect(module) {
    const exports = ["_arcade_start","_arcade_step","_arcade_key","_arcade_foreground","_arcade_pixels","_arcade_done"];
    module._arcade_foreground(1); module._arcade_key(0,1); module._arcade_step(); module._arcade_foreground(0);
    let noArchive = true;
    if (module._lab_unpack) {
        const ptr = module._malloc(12);
        try { module.HEAPU8.fill(0,ptr,ptr+12); noArchive = !module._lab_unpack(ptr,12); }
        finally { module._free(ptr); }
    }
    return {exports:exports.every(k => typeof module[k] === "function"), hasHeap:module.HEAPU16 instanceof Uint16Array,
        core:["_lab_start","_lab_shell_mode","_allinone_start"].some(k => k in module),
        pixels:module._arcade_pixels(), done:module._arcade_done(), noArchive};
}
function verify(result) {
    assert.deepEqual(result, Array(2).fill({exports:true, hasHeap:true, core:false, pixels:0, done:0, noArchive:true}));
    console.log("ALL IN ONE classic WASM: PASS (real modules, exported engine ABI, no second Core, no game requests)");
}

// The engine modules are web-only; install the two harmless globals used by
// Emscripten's loader and supply wasmBinary so this headless gate does no fetch.
async function nodeSmoke() {
    global.window = {};
    global.document = {currentScript:{src:"http://localhost/engines/doom.js"}};
    const result = [];
    for (const [name,factory] of [["doom","createAllInOneDoom"],["wolf","createAllInOneWolf"]]) {
        document.currentScript.src = "http://localhost/engines/" + name + ".js";
        vm.runInThisContext(fs.readFileSync(path.join(root,name + ".js"),"utf8"));
        const module = await global[factory]({wasmBinary:fs.readFileSync(path.join(root,name + ".wasm")),print:()=>{},printErr:()=>{}});
        result.push(inspect(module));
    }
    verify(result);
}

async function browserSmoke() {
    const playwright = require("playwright");
    await new Promise(resolve => server.listen(0,"127.0.0.1",resolve));
    const origin = "http://127.0.0.1:" + server.address().port;
    const browser = await playwright[process.env.BROWSER || "webkit"].launch(process.env.BROWSER_EXECUTABLE ? {executablePath:process.env.BROWSER_EXECUTABLE} : {});
    try {
        const page = await browser.newPage(), requests = [], errors = [];
        page.on("request", r => requests.push(r.url()));
        page.on("pageerror", e => errors.push(String(e)));
        await page.goto(origin);
        await page.addScriptTag({content:inspect.toString()});
        const result = await page.evaluate(async () => {
            const out = [];
            for (const factory of [createAllInOneDoom, createAllInOneWolf])
                out.push(inspect(await factory({print:()=>{},printErr:()=>{}})));
            return out;
        });
        verify(result);
        assert.deepEqual(errors, []);
        assert.ok(requests.every(url => url === origin + "/" || [...assets].some(name => url === origin + "/" + name)));
    } finally { await browser.close(); }
}

(async () => {
    for (const file of assets) assert.ok(fs.statSync(path.join(root,file)).size > 0);
    if (process.env.BROWSER === "node") await nodeSmoke();
    else await browserSmoke();
})().catch(error => { console.error(error); process.exitCode = 1; }).finally(()=>server.close());
