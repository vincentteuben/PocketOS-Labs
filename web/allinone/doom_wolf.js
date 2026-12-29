// PocketOS Labs ALL IN ONE - lazy, engine-only classic game adapters.
// SPDX-License-Identifier: GPL-2.0-or-later
// All game data is provided by the operator's local device; no data server.
(function (root) {
    "use strict";
    const base = new URL("engines/", document.currentScript.src);
    const doomCacheKey = new URL("../default-iwad.json", document.currentScript.src).href;
    const loadedScripts = new Map();
    const keyCodes = {
        ArrowUp: 0, KeyW: 0, ArrowDown: 1, KeyS: 1,
        ArrowLeft: 2, KeyA: 2, ArrowRight: 3, KeyD: 3,
        Space: 4, ControlLeft: 4, ControlRight: 4, KeyE: 5,
        Enter: 6, NumpadEnter: 6, Escape: 7, KeyQ: 8, KeyR: 9,
        Digit1: 10, Digit2: 11, Digit3: 12, Digit4: 13, Digit5: 14, Digit6: 15
    };
    // The pinned defaults from tools/shareware.py, not a network manifest.
    const doomCache = {path: "demo/DOOM1.WAD", bytes: 4196020,
        sha256: "bb449c7480e9a02a62012d041406e8e43daa51caa0650646d1307d8650b8f837"};
    const wolfHash = "cb2a2ef7ecef14152c65ff93cc3b84fbd3e8eb0c5c1de41a6fc8cdef559451a8";
    const wolfSize = 856401;

    function script(name) {
        if (!loadedScripts.has(name)) {
            const pending = new Promise((resolve, reject) => {
                const tag = document.createElement("script");
                tag.src = new URL(name, base).href;
                tag.onload = resolve;
                tag.onerror = () => { tag.remove(); reject(Error("Engine unavailable: " + name)); };
                document.head.appendChild(tag);
            }).catch(error => { loadedScripts.delete(name); throw error; });
            loadedScripts.set(name, pending);
        }
        return loadedScripts.get(name);
    }

    // A native Files dialog can hide Safari without changing the Core app.
    // Keep requests and completed selections independent of the visible panel.
    class FileSelection {
        constructor() { this.owner=0; this.prompts=new Map(); this.files=new Map(); }
        request(id,message) { this.prompts.set(id,message); }
        open(id) { this.owner=id; }
        message(id) { return this.prompts.get(id); }
        capture(file,activeId) {
            const id=this.owner;
            if(!file||!id||id!==activeId)return 0;
            this.owner=0;this.prompts.delete(id);this.files.set(id,file);
            return id;
        }
        take(id) {
            const file=this.files.get(id);
            this.files.delete(id);
            return file;
        }
        has(id) { return this.files.has(id); }
        cancel() { this.owner=0; }
    }

    async function readLocalFile(file) {
        try {
            const data=typeof file.arrayBuffer==="function"?await file.arrayBuffer():await new Promise((resolve,reject)=>{
                const reader=new FileReader();
                reader.onload=()=>resolve(reader.result);
                reader.onerror=()=>reject(reader.error);
                reader.onabort=()=>reject(Error("File read cancelled"));
                reader.readAsArrayBuffer(file);
            });
            if(!(data instanceof ArrayBuffer)||data.byteLength!==file.size)throw Error("Incomplete local file");
            return data;
        }catch(error){throw Error("Kan het lokale bestand niet lezen. Download het eerst in Bestanden en kies het opnieuw. "+(error?.message||""));}
    }

    async function readDoom(file) {
        let data;
        if (file) {
            if (file.size < 12 || file.size > 128 * 1024 * 1024)
                throw Error("Kies je eigen geldige DOOM IWAD (max. 128 MB).");
            data = await readLocalFile(file);
        } else {
            // Reuse only the root deployment's already downloaded, pinned record.
            // Never discover the network manifest or fetch a WAD from here.
            const record = await cachedRecord("pocketos-labs-doom-iwad-v1", "iwads", doomCacheKey, "readonly");
            if (!record || !record.manifest || record.manifest.path !== doomCache.path ||
                record.manifest.bytes !== doomCache.bytes || record.manifest.sha256 !== doomCache.sha256 ||
                !(record.data instanceof ArrayBuffer) || record.data.byteLength !== doomCache.bytes || !root.crypto?.subtle)
                throw Error("Geen geverifieerde lokale DOOM IWAD. Kies je eigen WAD.");
            const digest = new Uint8Array(await root.crypto.subtle.digest("SHA-256", record.data));
            const hash = Array.from(digest, b => b.toString(16).padStart(2, "0")).join("");
            if (hash !== doomCache.sha256) throw Error("Lokale DOOM IWAD checksum klopt niet. Kies je eigen WAD.");
            data = record.data;
        }
        if (data.byteLength < 12 || data.byteLength > 128 * 1024 * 1024) throw Error("Ongeldige WAD-grootte.");
        const bytes = new Uint8Array(data);
        const view = new DataView(bytes.buffer);
        if (String.fromCharCode(...bytes.slice(0, 4)) !== "IWAD") throw Error("Selecteer een IWAD, geen patch-WAD.");
        const count = view.getUint32(4, true), directory = view.getUint32(8, true);
        if (!count || count > 100000 || directory < 12 || directory + 16 * count > bytes.length) throw Error("Ongeldige WAD-directory.");
        for (let i = 0; i < count; ++i) {
            const at = directory + i * 16;
            if (view.getUint32(at, true) + view.getUint32(at + 4, true) > bytes.length) throw Error("Beschadigde WAD-lump.");
        }
        return bytes;
    }

    // Reuse the existing validated local cache, never transfer or retrieve the game itself.
    async function cachedRecord(database, storeName, key, mode, value) {
        if (!root.indexedDB) return null;
        let db;
        try {
            db = await new Promise((resolve, reject) => {
                const r = indexedDB.open(database, 1);
                let settled = false;
                const timer = setTimeout(() => { settled = true; reject(Error("Game cache timeout")); }, 1500);
                r.onupgradeneeded = () => {
                    if (!r.result.objectStoreNames.contains(storeName)) r.result.createObjectStore(storeName);
                };
                r.onsuccess = () => { clearTimeout(timer); if (settled) r.result.close(); else resolve(r.result); };
                r.onerror = r.onblocked = () => { clearTimeout(timer); settled = true; reject(Error("Game cache unavailable")); };
            });
            return await new Promise((resolve, reject) => {
                const tx = db.transaction(storeName, mode);
                const timer = setTimeout(() => { try { tx.abort(); } catch (_) {} reject(Error("Game cache timeout")); }, 1500);
                const store = tx.objectStore(storeName);
                const r = mode === "readonly" ? store.get(key) : store.put(value, key);
                tx.oncomplete = () => { clearTimeout(timer); resolve(r.result); };
                tx.onabort = tx.onerror = () => { clearTimeout(timer); reject(tx.error); };
            });
        } catch (_) { return null; }
        finally { if (db) db.close(); }
    }

    const cachedWolf = (mode, value) => cachedRecord("pocketos-labs-wolf-archive", "archives", "episode1-v1.4", mode, value);

    async function readWolf(file) {
        if(file&&file.size!==wolfSize)throw Error("Kies de originele 1wolf14.zip van je eigen apparaat.");
        const zip = file ? await readLocalFile(file) : await cachedWolf("readonly");
        if (!zip || zip.byteLength !== wolfSize) throw Error("Kies de originele 1wolf14.zip van je eigen apparaat.");
        const digest = Array.from(new Uint8Array(await crypto.subtle.digest("SHA-256", zip)), b => b.toString(16).padStart(2, "0")).join("");
        if (digest !== wolfHash) throw Error("1wolf14.zip SHA-256 klopt niet.");
        if (file) await cachedWolf("readwrite", zip);
        const view = new DataView(zip), end = zip.byteLength - 22;
        if (view.getUint32(end, true) !== 0x06054b50) throw Error("Ongeldige ZIP.");
        let at = view.getUint32(end + 16, true);
        for (let left = view.getUint16(end + 10, true); left; --left) {
            const size = view.getUint16(at + 28, true);
            const name = new TextDecoder().decode(new Uint8Array(zip, at + 46, size));
            if (name === "W3DSW14.SHR") {
                const local = view.getUint32(at + 42, true), start = local + 30 + view.getUint16(local + 26, true) + view.getUint16(local + 28, true);
                const packed = zip.slice(start, start + view.getUint32(at + 20, true));
                if (view.getUint16(at + 10, true) === 0) return new Uint8Array(packed);
                const stream = new Blob([packed]).stream().pipeThrough(new DecompressionStream("deflate-raw"));
                return new Uint8Array(await new Response(stream).arrayBuffer());
            }
            at += 46 + size + view.getUint16(at + 30, true) + view.getUint16(at + 32, true);
        }
        throw Error("W3DSW14.SHR ontbreekt.");
    }

    // Keep Wolf's sound output on the browser host's context if supplied. It is
    // not another operating system audio service. On HOME/PULSE stop scheduled PCM.
    class WolfPcm {
        constructor(context) {
            this.context = context;
            this.sources = new Set();
            this.next = 0;
            this.level = 100;
            if (context) {
                this.gain = context.createGain();
                this.gain.connect(context.destination);
            }
        }
        volume(percent) { this.level = Math.max(0, Math.min(100, percent)); if (this.gain) this.gain.gain.value = this.level / 100; }
        pause() {
            for (const source of this.sources) { try { source.stop(); } catch (_) {} }
            this.sources.clear();
            this.next = 0;
        }
        pump(engine) {
            const context = this.context, running = !!context && context.state === "running";
            const now = running ? context.currentTime : 0;
            if (this.next < now) this.next = now + .02;
            const frames = running ? Math.ceil((now + .1 - this.next) * 44100) : 735;
            if (frames < 256) return;
            const count = engine._arcade_mix(frames);
            if (!count || !running) return;
            const start = engine._arcade_sound() >>> 1, samples = engine.HEAP16.subarray(start, start + count * 2);
            const out = context.createBuffer(2, count, 44100);
            for (let side = 0; side < 2; ++side) {
                const channel = out.getChannelData(side);
                for (let i = 0; i < count; ++i) channel[i] = samples[2 * i + side] / 32768;
            }
            const source = context.createBufferSource();
            source.buffer = out;
            source.connect(this.gain);
            this.sources.add(source);
            source.onended = () => this.sources.delete(source);
            source.start(this.next);
            this.next += count / 44100;
        }
    }

    function timeoutSync(fs, populate) {
        return new Promise(resolve => {
            const timer = setTimeout(resolve, 1500);
            fs.syncfs(populate, () => { clearTimeout(timer); resolve(); });
        });
    }

    async function create(id, file, {onStatus = () => {}, audioContext = null} = {}) {
        if (id !== "DOOM" && id !== "WOLF3D") throw Error("Unknown classic engine");
        const doom = id === "DOOM", width = doom ? 320 : 640, height = doom ? 200 : 400;
        onStatus("Checking local game data…");
        const data = await (doom ? readDoom(file) : readWolf(file));
        onStatus("Loading engine…");
        if (doom && !root.LabAudio) await script("doom-audio.js");
        await script(doom ? "doom.js" : "wolf.js");
        const audio = doom ? new root.LabAudio() : new WolfPcm(audioContext);
        if (doom && audioContext) audio.initialize(audioContext);
        const factory = doom ? root.createAllInOneDoom : root.createAllInOneWolf;
        const engine = await factory({locateFile: name => new URL(name, base).href, labAudio: audio,
            print: line => console.debug(line), printErr: line => console.warn(line)});
        if (doom) engine.FS.writeFile("/game.wad", data);
        else {
            const ptr = engine._malloc(data.length);
            if (!ptr) throw Error("Not enough memory for game data");
            try {
                engine.HEAPU8.set(data, ptr);
                if (!engine._lab_unpack(ptr, data.length)) throw Error("Game data unpack failed");
            } finally { engine._free(ptr); }
            engine.FS.mkdir("/save");
            try { engine.FS.mount(engine.IDBFS, {}, "/save"); await timeoutSync(engine.FS, true); }
            catch (_) { /* engine can run with a temporary save directory */ }
        }

        let active = false, started = false, busy = false, failed = false, foreground = false;
        let frame = null, level = 100, saveStamp = "", frames = 0;
        const keys = new Map();
        const applied = new Set();
        let padMask = 0;
        const call = (name, type) => doom ? engine.ccall(name, type, [], [], {async: true}) : Promise.resolve(engine["_" + name]());
        function volume(value) {
            level = value;
            if (doom) audio.setSystemVolume(active ? level : 0);
            else audio.volume(active ? level : 0);
        }
        function apply() {
            if (busy) return;
            if (active !== foreground) {
                engine._arcade_foreground(active ? 1 : 0);
                foreground = active;
            }
            const desired = new Set(keys.values());
            for (let i=0;i<10;i++) if (padMask & (1<<i)) desired.add(i);
            for (const code of applied) if (!active || !desired.has(code)) {
                engine._arcade_key(code, 0); applied.delete(code);
            }
            if (active) for (const code of desired) if (!applied.has(code)) {
                engine._arcade_key(code, 1); applied.add(code);
            }
        }
        function persist() {
            if (doom) return;
            try {
                const stamp = engine.FS.readdir("/save").filter(n => n[0] !== ".").map(n => {
                    const s = engine.FS.stat("/save/" + n); return n + s.size + Number(s.mtime);
                }).join("|");
                if (stamp !== saveStamp) { saveStamp = stamp; void timeoutSync(engine.FS, false); }
            } catch (_) {}
        }
        function pause() {
            active = false; keys.clear(); padMask = 0; apply(); volume(level);
            if (doom) audio.setGameForeground(false); else { audio.pause(); if (!busy) persist(); }
        }
        return {
            width, height, get frames() { return frames; },
            async step() {
                if (!active || busy || failed) return;
                apply();
                busy = true;
                try {
                    if (!started) {
                        if (!(await call("arcade_start", "number"))) throw Error("Engine startup failed");
                        started = true;
                    }
                    if (active) await call("arcade_step", null);
                    if (engine._arcade_done()) throw Error("Engine exited. Reload this game to restart.");
                    const ptr = engine._arcade_pixels();
                    if (ptr) {
                        if (!frame) frame = new Uint16Array(width * height);
                        frame.set(engine.HEAPU16.subarray(ptr >>> 1, (ptr >>> 1) + frame.length));
                        ++frames;
                    }
                    if (!doom && active) audio.pump(engine);
                } catch (error) { failed = true; onStatus(error.message || String(error)); pause(); }
                finally { busy = false; apply(); if (!active) persist(); }
            },
            pixels: () => frame,
            key(code, down) {
                const key = Number.isInteger(code) ? code : keyCodes[code];
                if (!Number.isInteger(key) || key < 0 || key > 15) return false;
                if (down && active) keys.set(code, key); else keys.delete(code);
                apply();
                return true;
            },
            gamepad(mask) { padMask = active ? mask & 0x3ff : 0; apply(); },
            get inputMask() { return [...applied].reduce((mask,code)=>mask|(1<<code),0); },
            pause,
            resume() {
                if (failed) return;
                active = true; apply(); volume(level);
                if (doom) audio.setGameForeground(true);
            },
            volume,
            unlock() { if (doom) return audio.unlock(); if (audioContext) return audioContext.resume(); },
            failed: () => failed
        };
    }
    root.AllInOneClassic = {create,FileSelection};
})(window);
