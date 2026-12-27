// PocketOS Labs - browser controls. User-selected IWADs never leave this device.
// SPDX-License-Identifier: GPL-2.0-or-later
"use strict";

const $ = id => document.getElementById(id);
const audio = new LabAudio();
const issuedBootIds = new Set();

function allocateBootEuid() {
    for (let attempt = 0; attempt < 64; ++attempt) {
        const words = crypto.getRandomValues(new Uint32Array(2));
        if ((words[0] === 0 && words[1] === 0) ||
            (words[0] === 0xffffffff && words[1] === 0xffffffff)) continue;
        const key = words.join(":");
        if (issuedBootIds.has(key)) continue;
        issuedBootIds.add(key);
        return Array.from(words);
    }
    throw Error("PocketOS boot-EUID allocation failed");
}
const keyboard = new Map([
    ["ArrowUp", 0], ["KeyW", 0], ["ArrowDown", 1], ["KeyS", 1],
    ["ArrowLeft", 2], ["KeyA", 2], ["ArrowRight", 3], ["KeyD", 3],
    ["Space", 4], ["ControlLeft", 4], ["ControlRight", 4], ["KeyE", 5],
    ["Enter", 6], ["Escape", 7], ["KeyQ", 8], ["KeyR", 9],
    ["Digit1", 10], ["Digit2", 11], ["Digit3", 12], ["Digit4", 13], ["Digit5", 14], ["Digit6", 15]
]);
let moduleInstance, file = null, defaultWad = null, running = false, started = false;
let defaultLoad = null, defaultResult = null, defaultFailed = false, starting = false;
// Actual mode is read from the pinned Silk host after each serialized loop.
const MODE = {BOOT: 0, LAUNCHER: 1, DOOM: 2, PULSE: 3, OTHER: 4, TRANSITION: 5};
let mode = MODE.BOOT, immersive = false, touchOverlay = false, shellPointer = null;
const shellNav = new Map([
    ["ArrowLeft", 8], ["ArrowRight", 9], ["ArrowUp", 10], ["ArrowDown", 11],
    ["Enter", 12], ["Space", 12], ["PageDown", 13], ["PageUp", 14], ["Escape", 15]
]);
let diagnosticUntil = 0;
let lastDiagnostic = 0;
const held = new Map(), pendingRelease = new Map();
const screen = $("screen"), context = screen.getContext("2d", {alpha: false});
context.imageSmoothingEnabled = false;
const raster = context.createImageData(640, 480);

function status(message) { $("status").textContent = message; }

function showAudioDiagnostic() {
    diagnosticUntil = performance.now() + 12000;
    $("audioDiagnostic").hidden = false;
    updateAudioDiagnostic();
}

function updateAudioDiagnostic() {
    audio.measure();
    const now = performance.now();
    if (now - lastDiagnostic < 180) return;
    lastDiagnostic = now;
    const d = audio.diagnostic();
    $("audioRoute").textContent = "Audio: " + d.route;
    $("mute").textContent = d.muted ? "Sound off" : "Sound on";
    $("mute").setAttribute("aria-pressed", String(d.muted));
    $("audioDiagnostic").hidden = now >= diagnosticUntil;
    if (!$("audioDiagnostic").hidden) {
        $("audioDiagnostic").textContent = "Audio " + d.state + " / " + d.route +
            " · signaal " + (d.testPeak * 100).toFixed(0) + "% · FX " + d.effects +
            " · " + (d.instrumentBank || "legacy") + " · muziek " + d.songs + " · stemmen " + d.notes +
            (d.error ? " · " + d.error : "");
    }
}

setInterval(updateAudioDiagnostic, 50);

function refreshWadSelection() {
    const busy = starting || started;
    $("wad").disabled = busy;
    $("useDefault").hidden = !file || !defaultWad;
    $("useDefault").disabled = busy;
    $("start").disabled = busy || (!file && !defaultWad);
    if (file) $("fileName").textContent = file.name;
    else if (!defaultWad) $("fileName").textContent = "Geen WAD geselecteerd";
    else if (defaultResult) $("fileName").textContent = "DOOM Shareware · " +
        (defaultResult.cached ? "lokaal gecachet" : "gereed");
    else if (defaultFailed) $("fileName").textContent = "DOOM Shareware · tik op Start om opnieuw te proberen";
    else $("fileName").textContent = "DOOM Shareware · " + (defaultLoad ? "laden…" : "geselecteerd");
}

function preloadDefaultWad() {
    if (!defaultLoad) {
        defaultFailed = false;
        defaultLoad = WadCache.load(defaultWad, document.baseURI).then(result => {
            defaultResult = result;
            refreshWadSelection();
            return result;
        }, () => {
            defaultLoad = null;
            defaultFailed = true;
            refreshWadSelection();
            return null;
        });
        refreshWadSelection();
    }
    return defaultLoad;
}

async function discoverDefaultWad() {
    defaultWad = await WadCache.discover(document.baseURI);
    $("wadIntro").textContent = defaultWad ?
        "DOOM Shareware is standaard geselecteerd. Je kunt ook een eigen WAD kiezen." :
        "Kies je eigen DOOM- of DOOM II-WAD. Het bestand blijft op dit apparaat.";
    refreshWadSelection();
    // Start the verified public download early; preserve the on-demand
    // behaviour of an older private deployment or a CI fixture.
    if (defaultWad && defaultWad.sha256) preloadDefaultWad();
}
discoverDefaultWad();

function publishKeys() {
    let mask = 0;
    for (const {key} of held.values()) mask |= 1 << key;
    if (moduleInstance && started) moduleInstance.labKeyMask = mask;
    for (const button of document.querySelectorAll("[data-key]"))
        button.classList.toggle("pressed", !!(mask & (1 << Number(button.dataset.key))));
}

function press(id, key) {
    if (held.has(id)) return;
    if (pendingRelease.has(id)) clearTimeout(pendingRelease.get(id));
    pendingRelease.delete(id);
    held.set(id, {key, time: performance.now()});
    publishKeys();
}

function release(id, immediate = false) {
    const value = held.get(id);
    if (!value) return;
    const wait = immediate ? 0 : 85 - (performance.now() - value.time);
    if (wait > 0) {
        clearTimeout(pendingRelease.get(id));
        pendingRelease.set(id, setTimeout(() => release(id, true), wait));
        return;
    }
    pendingRelease.delete(id);
    held.delete(id);
    publishKeys();
}

function releaseAll() {
    for (const timer of pendingRelease.values()) clearTimeout(timer);
    pendingRelease.clear();
    held.clear();
    publishKeys();
}

for (const button of document.querySelectorAll("[data-key]")) {
    button.addEventListener("pointerdown", event => {
        if (!running || mode !== MODE.DOOM) return;
        event.preventDefault();
        button.setPointerCapture(event.pointerId);
        press("p" + event.pointerId, Number(button.dataset.key));
    });
    for (const name of ["pointerup", "pointercancel", "lostpointercapture"])
        button.addEventListener(name, event => release("p" + event.pointerId, name === "pointercancel"));
}
function shellCommand(command) {
    if (!running || !moduleInstance) return;
    releaseAll();
    const queue = moduleInstance.labShellQueue;
    if (queue.length < 16) queue.push(command);
}

function packedTouch(event, down) {
    const rect = screen.getBoundingClientRect();
    const x = Math.max(0, Math.min(639, Math.floor((event.clientX - rect.left) * 640 / rect.width)));
    const y = Math.max(0, Math.min(479, Math.floor((event.clientY - rect.top) * 480 / rect.height)));
    return (1 << 21) | (down ? 1 << 20 : 0) | (y << 10) | x;
}

function queueTouch(event, down, move = false) {
    if (!running || !moduleInstance) return;
    const queue = moduleInstance.labTouchQueue;
    const sample = packedTouch(event, down);
    // Keep press/release endpoints. Coalesce only intermediate move samples.
    if (move && queue.length > 1 && (queue[queue.length - 1] & (1 << 20))) queue[queue.length - 1] = sample;
    else if (queue.length < 63) queue.push(sample);
    else if (!down) queue.push(sample);
}

screen.addEventListener("pointerdown", event => {
    if (!running || shellPointer !== null) return;
    event.preventDefault();
    shellPointer = event.pointerId;
    screen.setPointerCapture(event.pointerId);
    queueTouch(event, true);
});
screen.addEventListener("pointermove", event => {
    if (event.pointerId === shellPointer) queueTouch(event, true, true);
});
function endTouch(event) {
    if (event.pointerId !== shellPointer) return;
    // The pinned Silk recognizer uses the last DOWN point to classify release.
    queueTouch(event, true, true);
    queueTouch(event, false);
    shellPointer = null;
}
screen.addEventListener("pointerup", endTouch);
screen.addEventListener("pointercancel", endTouch);
screen.addEventListener("lostpointercapture", endTouch);

function presentationMode() {
    document.body.classList.toggle("immersive", immersive);
    $("immersiveHud").hidden = !immersive;
    $("fullscreen").setAttribute("aria-pressed", String(immersive));
    $("touchToggle").setAttribute("aria-pressed", String(touchOverlay));
    $("controls").hidden = mode !== MODE.DOOM || (immersive && !touchOverlay);
    document.body.dataset.shell = Object.keys(MODE).find(key => MODE[key] === mode).toLowerCase();
}

function syncMode(next) {
    if (mode === next) return;
    releaseAll();
    mode = next;
    audio.setGameForeground(mode === MODE.DOOM && !document.hidden);
    presentationMode();
}

async function toggleFullscreen() {
    immersive = !immersive;
    presentationMode();
    if (immersive && document.fullscreenEnabled && document.documentElement.requestFullscreen) {
        try { await document.documentElement.requestFullscreen(); } catch { /* iPad webapp/viewport fallback */ }
    } else if (!immersive && document.fullscreenElement && document.exitFullscreen) {
        try { await document.exitFullscreen(); } catch {}
    }
}

document.addEventListener("fullscreenchange", () => {
    if (!document.fullscreenElement && immersive && !document.querySelector(":fullscreen")) {
        immersive = false;
        presentationMode();
    }
});

$("fullscreen").addEventListener("click", toggleFullscreen);
$("immersiveExit").addEventListener("click", toggleFullscreen);
$("immersiveMenu").addEventListener("click", () => {
    $("immersiveActions").hidden = !$("immersiveActions").hidden;
    $("immersiveMenu").setAttribute("aria-expanded", String(!$("immersiveActions").hidden));
});
$("touchToggle").addEventListener("click", () => {
    touchOverlay = !touchOverlay;
    presentationMode();
});
for (const id of ["home", "immersiveHome"]) $(id).addEventListener("click", () => shellCommand(1));
for (const id of ["pulse", "immersivePulse"]) $(id).addEventListener("click", () => shellCommand(2));

window.addEventListener("keydown", event => {
    if (event.code === "F10") { event.preventDefault(); if (!event.repeat) toggleFullscreen(); return; }
    if (!running) return;
    if (event.code === "F1" || event.code === "Home" || event.code === "F2") {
        event.preventDefault();
        if (!event.repeat) shellCommand(event.code === "F2" ? 2 : 1);
        return;
    }
    if (mode === MODE.DOOM && keyboard.has(event.code)) {
        event.preventDefault();
        press(event.code, keyboard.get(event.code));
    } else if (mode !== MODE.DOOM && shellNav.has(event.code)) {
        event.preventDefault();
        if (!event.repeat) shellCommand(shellNav.get(event.code));
    }
});
window.addEventListener("keyup", event => {
    if (held.has(event.code)) { event.preventDefault(); release(event.code); }
});
window.addEventListener("blur", releaseAll);
document.addEventListener("visibilitychange", () => {
    releaseAll();
    if (!moduleInstance) return;
    if (document.hidden) {
        audio.setGameForeground(false);
        moduleInstance.labClockReset = 1;
    } else if (mode === MODE.DOOM) audio.setGameForeground(true);
});

$("wad").addEventListener("change", () => {
    file = $("wad").files[0] || null;
    refreshWadSelection();
});
$("useDefault").addEventListener("click", () => {
    $("wad").value = "";
    file = null;
    refreshWadSelection();
});

async function validWad(file) {
    if (!file || file.size < 12 || file.size > 64 * 1024 * 1024) throw Error("Kies een IWAD van maximaal 64 MiB.");
    const bytes = new Uint8Array(await file.arrayBuffer());
    const view = new DataView(bytes.buffer);
    if (String.fromCharCode(...bytes.slice(0, 4)) !== "IWAD") throw Error("Dit is geen DOOM IWAD.");
    const count = view.getUint32(4, true), offset = view.getUint32(8, true);
    if (count < 1 || count > 100000 || offset > bytes.length || count * 16 > bytes.length - offset) throw Error("Ongeldige WAD-directory.");
    let palette = false, level = false;
    for (let i = 0; i < count; i++) {
        const pos = offset + i * 16;
        const start = view.getUint32(pos, true), len = view.getUint32(pos + 4, true);
        if (start > bytes.length || len > bytes.length - start) throw Error("Ongeldige WAD-lump.");
        const name = String.fromCharCode(...bytes.subarray(pos + 8, pos + 16)).replace(/\0.*$/, "");
        if (name === "PLAYPAL") palette = true;
        if (name === "E1M1" || name === "MAP01") level = true;
    }
    if (!palette || !level) throw Error("Kies een DOOM-compatibele IWAD.");
    return bytes;
}

$("start").addEventListener("click", async () => {
    if ((!file && !defaultWad) || started || starting) return;
    starting = true;
    let selected = file;
    refreshWadSelection();
    status("PocketOS en geluid starten…");
    try {
        // A missing audio route must not prevent the known-good game from starting.
        // The test/route buttons can recover audio without restarting the engine.
        try { await audio.unlock({test: true}); }
        catch (error) { audio.lastError = String(error.message || error); showAudioDiagnostic(); }

        if (!selected) {
            const result = await preloadDefaultWad();
            if (!result) throw Error("Standaard-WAD niet beschikbaar; probeer opnieuw of kies je eigen bestand.");
            selected = result.blob;
        }
        const bytes = await validWad(selected);
        moduleInstance = await createDoomLab({
            labAudio: audio, labTouchQueue: [], labShellQueue: [], labBrightness: 100,
            print: line => console.debug(line),
            printErr: line => console.warn(line)
        });
        moduleInstance.FS.writeFile("/game.wad", bytes);
        started = true;
        const ok = await moduleInstance.ccall("lab_start", "number", ["number", "number"], allocateBootEuid(), {async: true});
        if (!ok) throw Error("PocketOS Core kon niet starten.");
        running = true;
        $("setup").hidden = true;
        $("game").hidden = false;
        $("reset").hidden = false;
        $("home").hidden = false;
        $("pulse").hidden = false;
        presentationMode();
        status("");
        requestAnimationFrame(loop);
    } catch (error) {
        status(String(error && error.message || error) + (started ? " · Herlaad om opnieuw te proberen." : ""));
        if (started) $("reset").hidden = false;
    } finally {
        starting = false;
        refreshWadSelection();
    }
});

let lastCount = 0, fpsBase = 0, fpsCount = 0;
async function loop(now) {
    if (!running) return;
    if (document.hidden) { requestAnimationFrame(loop); return; }
    try {
        // Exactly one asynchronous engine tick at a time; user keys remain responsive
        // while the original engine waits for its 35-Hz simulation timer.
        await moduleInstance.ccall("lab_step", null, [], [], {async: true});
        syncMode(moduleInstance._lab_shell_mode());
        if (moduleInstance.labRestart) { location.reload(); return; }
        screen.style.filter = "brightness(" + (moduleInstance.labBrightness / 100) + ")";
        const presented = moduleInstance._lab_frames() >>> 0;
        if (presented !== lastCount) {
            lastCount = presented;
            const ptr = moduleInstance._lab_pixels() >>> 1;
            const pixels = moduleInstance.HEAPU16.subarray(ptr, ptr + 640 * 480);
            for (let i = 0, j = 0; i < pixels.length; i++, j += 4) {
                const p = pixels[i];
                raster.data[j] = ((p >>> 11) * 255 / 31) | 0;
                raster.data[j+1] = (((p >>> 5) & 63) * 255 / 63) | 0;
                raster.data[j+2] = ((p & 31) * 255 / 31) | 0;
                raster.data[j+3] = 255;
            }
            context.putImageData(raster, 0, 0);
        }
        if (!fpsBase) { fpsBase = now; fpsCount = presented; }
        if (now - fpsBase >= 1000) {
            $("fps").textContent = ((presented - fpsCount) * 1000 / (now - fpsBase)).toFixed(1) + " FPS";
            $("immersiveFps").textContent = $("fps").textContent;
            fpsBase = now;
            fpsCount = presented;
        }
    } catch (error) {
        running = false;
        releaseAll();
        audio.stopSong();
        status("Engine gestopt. Kies Nieuwe WAD om opnieuw te starten.");
        console.warn(error);
    }
    if (running) requestAnimationFrame(loop);
}

$("testAudio").addEventListener("click", async () => {
    try { await audio.unlock({test: true}); }
    catch (error) { audio.lastError = String(error.message || error); }
    showAudioDiagnostic();
});
$("audioRoute").addEventListener("click", async () => {
    try { await audio.unlock({test: true, route: audio.route === "direct" ? "media" : "direct"}); }
    catch (error) { audio.lastError = String(error.message || error); }
    showAudioDiagnostic();
});
$("mute").addEventListener("click", async () => {
    if (!audio.ctx || audio.ctx.state !== "running") {
        try { await audio.unlock(); } catch (error) { status(error.message); return; }
        audio.setMuted(false);
    } else audio.setMuted(!audio.muted);
    $("mute").textContent = audio.muted ? "Sound off" : "Sound on";
    $("mute").setAttribute("aria-pressed", String(audio.muted));
});
$("reset").addEventListener("click", () => location.reload());
