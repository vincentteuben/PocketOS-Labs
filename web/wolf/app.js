// PocketOS Labs - the browser around PocketOS and Wolfenstein 3D.
// SPDX-License-Identifier: GPL-2.0-or-later
"use strict";

const $ = id => document.getElementById(id);
const MODES = ["boot", "launcher", "wolf", "pulse", "other", "transition"];
const sound = new WolfSound();
const canvas = $("screen"), context = canvas.getContext("2d", {alpha: false});
const raster = context.createImageData(640, 480);
let engine = null, running = false, paused = false, mode = "boot", shellPointer = null, savedStamp = "";

function status(message) { $("status").textContent = message; }

// ---- The original archive: check it, unpack it, never change it -------------

// No game data is retrieved over the network. The player supplies the archive.
const ARCHIVE_SIZE = 856401;
const ARCHIVE_SHA256 = "cb2a2ef7ecef14152c65ff93cc3b84fbd3e8eb0c5c1de41a6fc8cdef559451a8";

async function loadShareware(file) {
    if (!file) throw Error("Kies eerst je eigen originele 1wolf14.zip.");
    if (file.size !== ARCHIVE_SIZE) throw Error("Dit is niet de originele 1wolf14.zip (verkeerde bestandsgrootte).");
    const zip = await file.arrayBuffer();
    const digest = Array.from(new Uint8Array(await crypto.subtle.digest("SHA-256", zip)),
        byte => byte.toString(16).padStart(2, "0")).join("");
    if (digest !== ARCHIVE_SHA256) throw Error("Dit is niet de originele 1wolf14.zip (SHA-256 klopt niet).");
    return zip;
}

// Store only the player's verified ZIP in a separate database from saved games.
const ARCHIVE_DB = "pocketos-labs-wolf-archive";
const ARCHIVE_STORE = "archives";
const ARCHIVE_KEY = "episode1-v1.4";

function archiveDatabase() {
    return new Promise((resolve, reject) => {
        const request = indexedDB.open(ARCHIVE_DB, 1);
        let abandoned = false;
        const timer = setTimeout(() => {
            abandoned = true;
            reject(Error("Lokale opslag reageert niet."));
        }, 5000);
        request.onupgradeneeded = () => {
            if (!request.result.objectStoreNames.contains(ARCHIVE_STORE))
                request.result.createObjectStore(ARCHIVE_STORE);
        };
        request.onerror = () => { clearTimeout(timer); reject(request.error); };
        request.onblocked = () => {
            clearTimeout(timer);
            abandoned = true;
            reject(Error("Lokale opslag is geblokkeerd."));
        };
        request.onsuccess = () => {
            clearTimeout(timer);
            if (abandoned) request.result.close();
            else resolve(request.result);
        };
    });
}

async function archiveStorage(mode, operation) {
    const db = await archiveDatabase();
    try {
        return await new Promise((resolve, reject) => {
            const transaction = db.transaction(ARCHIVE_STORE, mode);
            const timer = setTimeout(() => {
                try { transaction.abort(); } catch (_) {}
                reject(Error("Lokale opslag reageert niet."));
            }, 5000);
            transaction.onabort = () => {
                clearTimeout(timer);
                reject(transaction.error || Error("Lokale opslag is afgebroken."));
            };
            let request;
            try { request = operation(transaction.objectStore(ARCHIVE_STORE)); }
            catch (error) {
                clearTimeout(timer);
                transaction.abort();
                reject(error);
                return;
            }
            transaction.oncomplete = () => {
                clearTimeout(timer);
                resolve(request.result);
            };
        });
    } finally { db.close(); }
}

function cachedArchive() {
    return archiveStorage("readonly", store => store.get(ARCHIVE_KEY));
}

function rememberArchive(zip) {
    return archiveStorage("readwrite", store => store.put(zip, ARCHIVE_KEY));
}

function forgetArchive() {
    return archiveStorage("readwrite", store => store.delete(ARCHIVE_KEY));
}


async function unzip(zip, wanted) {
    const view = new DataView(zip);
    // The archive has no comment, so the end record is the last 22 bytes.
    const end = zip.byteLength - 22;
    if (view.getUint32(end, true) !== 0x06054b50) throw Error("Het spelbestand is geen geldig zip-bestand.");
    let at = view.getUint32(end + 16, true);
    for (let left = view.getUint16(end + 10, true); left > 0; --left) {
        const length = view.getUint16(at + 28, true);
        const name = new TextDecoder().decode(new Uint8Array(zip, at + 46, length));
        if (name === wanted) {
            const local = view.getUint32(at + 42, true);
            const start = local + 30 + view.getUint16(local + 26, true) + view.getUint16(local + 28, true);
            const packed = new Blob([zip.slice(start, start + view.getUint32(at + 20, true))]);
            if (view.getUint16(at + 10, true) === 0) return new Uint8Array(await packed.arrayBuffer());
            const plain = packed.stream().pipeThrough(new DecompressionStream("deflate-raw"));
            return new Uint8Array(await new Response(plain).arrayBuffer());
        }
        at += 46 + length + view.getUint16(at + 30, true) + view.getUint16(at + 32, true);
    }
    throw Error(wanted + " ontbreekt in het spelbestand.");
}

async function prepare(zip) {
    status("Spel klaarzetten…");
    const installer = await unzip(zip, "W3DSW14.SHR");
    engine = await createWolfLab({
        labAudio: sound, labTouchQueue: [], labShellQueue: [], labKeyQueue: [], labBrightness: 100,
        print: line => console.debug(line), printErr: line => { console.warn(line); engineMessage = line; }
    });
    const memory = engine._malloc(installer.length);
    engine.HEAPU8.set(installer, memory);
    let files;
    try { files = engine._lab_unpack(memory, installer.length); }
    finally { engine._free(memory); }
    if (!files) throw Error("Het spelbestand kon niet worden uitgepakt.");
    // The text uses the DOS character set; only its frames and bullets are not ASCII.
    $("vendorText").textContent = Array.from(engine.FS.readFile("/vendor.doc"),
        c => c === 13 || c === 26 ? "" : c < 127 ? String.fromCharCode(c) : "■").join("");

    engine.FS.mkdir("/save");
    engine.FS.mount(engine.IDBFS, {}, "/save");
    await new Promise(done => engine.FS.syncfs(true, error => {
        if (error) status("Bewaren lukt niet in deze browser. Spelen wel.");
        done();
    }));
    savedStamp = saveStamp();
    if ($("status").textContent.startsWith("Spel klaarzetten")) status("");
}
let engineMessage = "";

// ---- Saved games -------------------------------------------------------------

function saves() { return engine.FS.readdir("/save").filter(name => /^savegam/i.test(name)); }

function saveStamp() {
    return engine.FS.readdir("/save").filter(name => name[0] !== ".").map(name => {
        const file = engine.FS.stat("/save/" + name);
        return name + file.size + "@" + Number(file.mtime);
    }).join();
}

function keepSaves() {
    const stamp = saveStamp();
    if (stamp === savedStamp) return Promise.resolve();
    savedStamp = stamp;
    return new Promise(done => engine.FS.syncfs(false, error => {
        if (error) { savedStamp = ""; status("Bewaren in deze browser is mislukt."); }
        done();
    }));
}

// ---- Keys and touch ------------------------------------------------------------

const SCANCODE = 0x40000000;
const KEYS = {
    ArrowRight: SCANCODE | 79, ArrowLeft: SCANCODE | 80, ArrowDown: SCANCODE | 81, ArrowUp: SCANCODE | 82,
    ControlLeft: SCANCODE | 224, ControlRight: SCANCODE | 224, ShiftLeft: SCANCODE | 225, ShiftRight: SCANCODE | 225,
    AltLeft: SCANCODE | 226, Pause: SCANCODE | 72, Enter: 13, NumpadEnter: 13, Escape: 27, Backspace: 8, Tab: 9, Space: 32
};
const WALK = {KeyW: "ArrowUp", KeyA: "ArrowLeft", KeyS: "ArrowDown", KeyD: "ArrowRight"};
const SHELL = {ArrowLeft: 8, ArrowRight: 9, ArrowUp: 10, ArrowDown: 11, Enter: 12, Space: 12, PageDown: 13, PageUp: 14, Escape: 15};
const held = new Map();

function engineKey(code) {
    if (WALK[code] && engine._lab_playing()) code = WALK[code];
    if (KEYS[code]) return KEYS[code];
    if (/^Key[A-Z]$/.test(code)) return code.charCodeAt(3) + 32;
    if (/^Digit[0-9]$/.test(code)) return code.charCodeAt(5);
    return 0;
}

function press(id, code) {
    if (held.has(id)) return;
    const key = engineKey(code);
    if (!key) return;
    held.set(id, {key, since: performance.now()});
    engine.labKeyQueue.push(key);
}

function release(id) {
    const entry = held.get(id);
    if (!entry || entry.leaving) return;
    // The engine looks at the keys once per frame: a quick tap must last a little.
    entry.leaving = true;
    const drop = () => { if (held.get(id) === entry) { held.delete(id); engine.labKeyQueue.push(-entry.key); } };
    const wait = 85 - (performance.now() - entry.since);
    if (wait > 0) setTimeout(drop, wait); else drop();
}

function releaseAll() {
    for (const entry of held.values()) engine.labKeyQueue.push(-entry.key);
    held.clear();
}

for (const button of document.querySelectorAll("[data-key]")) {
    button.addEventListener("pointerdown", event => {
        if (mode !== "wolf") return;
        event.preventDefault();
        button.setPointerCapture(event.pointerId);
        button.classList.add("pressed");
        press("p" + event.pointerId, button.dataset.key);
    });
    for (const name of ["pointerup", "pointercancel", "lostpointercapture"])
        button.addEventListener(name, event => { button.classList.remove("pressed"); release("p" + event.pointerId); });
}

function shellCommand(command) {
    if (running && engine.labShellQueue.length < 16) engine.labShellQueue.push(command);
}

window.addEventListener("keydown", event => {
    if (event.code === "F10") { event.preventDefault(); if (!event.repeat) toggleFullscreen(); return; }
    if (!running || event.metaKey) return;
    if (event.code === "F1" || event.code === "Home" || event.code === "F2") {
        event.preventDefault();
        if (!event.repeat) shellCommand(event.code === "F2" ? 2 : 1);
    } else if (mode === "wolf") {
        if (!engineKey(event.code)) return;
        event.preventDefault();
        if (!event.repeat) press(event.code, event.code);
    } else if (SHELL[event.code]) {
        event.preventDefault();
        if (!event.repeat) shellCommand(SHELL[event.code]);
    }
});
window.addEventListener("keyup", event => { if (held.has(event.code)) { event.preventDefault(); release(event.code); } });

// Without focus the keys do nothing here, and the player may not even see the page.
function setPaused(on) {
    if (paused === on) return;
    paused = on;
    $("paused").hidden = !on;
    if (!on) engine.labClockReset = 1;
}
window.addEventListener("blur", () => {
    if (!running) return;
    releaseAll();
    if (mode === "wolf") { setPaused(true); keepSaves(); }
});
window.addEventListener("focus", () => setPaused(false));
window.addEventListener("pointerdown", () => setPaused(false));
document.addEventListener("visibilitychange", () => {
    if (!running) return;
    releaseAll();
    if (document.hidden) { engine.labClockReset = 1; keepSaves(); }
});

// Touches on the picture belong to PocketOS: swipe up is HOME, down from the top is PULSE.
function queueTouch(event, down, move) {
    const area = canvas.getBoundingClientRect(), queue = engine.labTouchQueue;
    const x = Math.max(0, Math.min(639, Math.floor((event.clientX - area.left) * 640 / area.width)));
    const y = Math.max(0, Math.min(479, Math.floor((event.clientY - area.top) * 480 / area.height)));
    const sample = 1 << 21 | (down ? 1 << 20 : 0) | y << 10 | x;
    if (move && queue.length > 1 && queue.at(-1) & 1 << 20) queue[queue.length - 1] = sample;
    else if (queue.length < 63 || !down) queue.push(sample);
}
canvas.addEventListener("pointerdown", event => {
    if (!running || shellPointer !== null) return;
    event.preventDefault();
    shellPointer = event.pointerId;
    canvas.setPointerCapture(event.pointerId);
    queueTouch(event, true, false);
});
canvas.addEventListener("pointermove", event => { if (event.pointerId === shellPointer) queueTouch(event, true, true); });
for (const name of ["pointerup", "pointercancel", "lostpointercapture"]) {
    canvas.addEventListener(name, event => {
        if (event.pointerId !== shellPointer) return;
        shellPointer = null;
        queueTouch(event, true, true);
        queueTouch(event, false, false);
    });
}

$("home").addEventListener("click", () => { shellCommand(1); $("home").blur(); });
$("pulse").addEventListener("click", () => { shellCommand(2); $("pulse").blur(); });
$("mute").addEventListener("click", async () => {
    await sound.unlock();
    sound.setMuted(!sound.muted);
    $("mute").textContent = sound.muted ? "Geluid uit" : "Geluid aan";
    $("mute").setAttribute("aria-pressed", String(sound.muted));
    $("mute").blur();
});

function immersive(on) {
    document.body.classList.toggle("immersive", on);
    $("fullscreen").setAttribute("aria-pressed", String(on));
    $("immersiveHud").hidden = !on;
    $("immersiveHome").disabled = !running;
    $("immersivePulse").disabled = !running;
}

async function toggleFullscreen() {
    const on = !document.body.classList.contains("immersive");
    immersive(on);
    try {
        const root = document.documentElement;
        if (on) {
            const enter = root.requestFullscreen || root.webkitRequestFullscreen;
            if (!enter) throw Error("Fullscreen unavailable");
            await enter.call(root);
        } else {
            const exit = document.exitFullscreen || document.webkitExitFullscreen;
            if ((document.fullscreenElement || document.webkitFullscreenElement) && exit) await exit.call(document);
        }
    } catch (_) {
        if (on) status("Safari: Deel → Zet op beginscherm voor spelen zonder browserbalk.");
    }
}
$("fullscreen").addEventListener("click", () => { toggleFullscreen(); $("fullscreen").blur(); });
$("immersiveExit").addEventListener("click", () => toggleFullscreen());
$("immersiveHome").addEventListener("click", () => shellCommand(1));
$("immersivePulse").addEventListener("click", () => shellCommand(2));
const fullscreenChanged = () => {
    if (!document.fullscreenElement && !document.webkitFullscreenElement) immersive(false);
};
document.addEventListener("fullscreenchange", fullscreenChanged);
document.addEventListener("webkitfullscreenchange", fullscreenChanged);

// ---- Start and the frame loop -----------------------------------------------------

function setMode(next) {
    if (mode === next) return;
    releaseAll();
    mode = next;
    $("controls").hidden = mode !== "wolf";
    // style.css of the DOOM page knows the game view by this name.
    document.body.dataset.shell = mode === "wolf" ? "doom" : mode;
}

function bootIdentity() {
    for (;;) {
        const words = crypto.getRandomValues(new Uint32Array(2));
        if (words.some(word => word !== 0) && words.some(word => word !== 0xffffffff)) return words;
    }
}

$("start").addEventListener("click", async () => {
    $("start").disabled = true;
    try { await sound.unlock(); } catch { status("Geluid lukt niet in deze browser."); }
    if (!engine._lab_start(...bootIdentity())) { status("PocketOS kon niet starten. Herlaad de pagina."); return; }
    running = true;
    immersive(document.body.classList.contains("immersive"));
    $("setup").hidden = true;
    for (const id of ["game", "home", "pulse"]) $(id).hidden = false;
    requestAnimationFrame(frame);
});

let lastPicture = 0, second = 0, counted = 0, lastKeep = 0;

function draw() {
    const start = engine._lab_pixels() >>> 1;
    const pixels = engine.HEAPU16.subarray(start, start + 640 * 480), out = raster.data;
    for (let i = 0, j = 0; i < pixels.length; ++i, j += 4) {
        const p = pixels[i];
        out[j] = (p >>> 11) * 255 / 31;
        out[j + 1] = (p >>> 5 & 63) * 255 / 63;
        out[j + 2] = (p & 31) * 255 / 31;
        out[j + 3] = 255;
    }
    context.putImageData(raster, 0, 0);
}

function stop(message) {
    running = false;
    keepSaves().then(() => { if (message) status(message + " Herlaad de pagina om opnieuw te starten."); else location.reload(); });
}

function frame(now) {
    if (!running) return;
    requestAnimationFrame(frame);
    if (document.hidden || paused) return;
    try {
        engine._lab_step();
        setMode(MODES[engine._lab_shell_mode()]);
        if (engine.labExit) { stop(engine.labExit > 1 ? "Het spel is gestopt: " + engineMessage : ""); return; }
        if (engine.labRestart) { stop(""); return; }
        if (mode === "wolf") sound.pump(engine);
    } catch (error) {
        console.error(error);
        stop("Het spel is vastgelopen.");
        return;
    }
    canvas.style.filter = engine.labBrightness < 100 ? "brightness(" + engine.labBrightness / 100 + ")" : "";
    const picture = engine._lab_frames() >>> 0;
    if (picture !== lastPicture) { lastPicture = picture; draw(); }
    if (now - second >= 1000) {
        $("fps").textContent = Math.round((picture - counted) * 1000 / (now - second)) + " FPS";
        second = now;
        counted = picture;
    }
    if (now - lastKeep > 1000) { lastKeep = now; keepSaves(); }
}

// ---- Local archive setup -----------------------------------------------------

function resetArchive() {
    $("start").disabled = true;
    $("vendorText").textContent = "";
    engine = null;
}

function archiveBusy(busy) {
    $("archive").disabled = busy;
    $("forgetArchive").disabled = busy;
}

function chooseArchive(message = "Selecteer je eigen originele 1wolf14.zip om te beginnen.") {
    $("archiveName").textContent = "Geen spelbestand geselecteerd.";
    status(message);
}

async function restoreArchive() {
    archiveBusy(true);
    status("Lokale ZIP controleren…");
    try {
        const cached = await cachedArchive();
        if (cached === undefined) { chooseArchive(); return; }
        $("forgetArchive").hidden = false;
        let zip;
        try {
            // Never trust IndexedDB: run the very same size and SHA-256 checks.
            if (!(cached instanceof ArrayBuffer)) throw Error("Onbekend cacheformaat.");
            zip = await loadShareware(new Blob([cached]));
        } catch (_) {
            try {
                await forgetArchive();
                $("forgetArchive").hidden = true;
                chooseArchive("Lokale ZIP ongeldig. Selecteer opnieuw je originele 1wolf14.zip.");
            } catch (_) {
                chooseArchive("Lokale ZIP ongeldig en kon niet worden gewist. Selecteer opnieuw.");
            }
            return;
        }
        try {
            await prepare(zip);
            $("archiveName").textContent = "Originele ZIP automatisch lokaal geladen.";
            $("start").disabled = false;
        } catch (error) {
            resetArchive();
            $("archiveName").textContent = "Originele ZIP geverifieerd en lokaal bewaard.";
            status("Spel kon niet worden klaargezet. Herlaad de pagina. " + String(error.message || error));
        }
    } catch (_) {
        chooseArchive("Lokale opslag niet beschikbaar. Selecteer je originele 1wolf14.zip.");
    } finally { archiveBusy(false); }
}

$("archive").addEventListener("change", async () => {
    const picker = $("archive"), file = picker.files[0];
    if (!file) return;
    resetArchive();
    archiveBusy(true);
    try {
        const zip = await loadShareware(file);
        await prepare(zip);
        try {
            await rememberArchive(zip);
            $("forgetArchive").hidden = false;
            $("archiveName").textContent = "Originele ZIP geverifieerd en lokaal bewaard.";
        } catch (_) {
            $("archiveName").textContent = "Originele ZIP geverifieerd. Lokaal bewaren lukt niet; selecteer na herladen opnieuw.";
        }
        $("start").disabled = false;
    } catch (error) {
        resetArchive();
        picker.value = "";
        $("archiveName").textContent = "Geen geldig spelbestand geselecteerd.";
        status(String(error.message || error));
    } finally { archiveBusy(false); }
});

$("forgetArchive").addEventListener("click", async () => {
    archiveBusy(true);
    $("start").disabled = true;
    const wasReady = engine !== null;
    try {
        await forgetArchive();
        resetArchive();
        $("archive").value = "";
        $("forgetArchive").hidden = true;
        chooseArchive("Lokale ZIP gewist. Opgeslagen spellen zijn behouden.");
    } catch (_) {
        status("Lokale ZIP kon niet worden gewist. Probeer opnieuw.");
        $("start").disabled = !wasReady;
    } finally { archiveBusy(false); }
});

restoreArchive();

// Read-only view for the acceptance test.
window.WolfLab = {
    saves,
    saveName: name => String.fromCharCode(...engine.FS.readFile("/save/" + name).subarray(0, 32)).split("\0")[0],
    fileSize: name => engine.FS.stat("/" + name).size,
    state() {
        const at = engine._lab_observe() >>> 2;
        const [level, health, ammo, x, y, angle, doors] = engine.HEAP32.subarray(at, at + 7);
        return {mode, playing: !!engine._lab_playing(), menu: !!engine._lab_menu(), clock: engine._lab_clock() >>> 0,
            level, health, ammo, x: x / 65536, y: y / 65536, angle, doors,
            mixed: sound.mixed, peak: sound.peak, gain: sound.level()};
    }
};
