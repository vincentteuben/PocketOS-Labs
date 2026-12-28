"use strict";
(() => {
    const $ = id => document.getElementById(id);
    const screen = $("screen"), status = $("status"), soundButton = $("sound");
    const W = screen.width, H = screen.height, BLOCK = 256, SAVE = "pocketos.casibari.save.v1";
    const gfx = screen.getContext("2d", {alpha: false});
    const frame = gfx.createImageData(W, H), rgba = new Uint32Array(frame.data.buffer);
    const colors = new Uint32Array(65536);
    for (let i = 0; i < colors.length; i++) {
        const r = Math.round((i >> 11 & 31) * 255 / 31), g = Math.round((i >> 5 & 63) * 255 / 63), b = Math.round((i & 31) * 255 / 31);
        colors[i] = (0xff000000 | b << 16 | g << 8 | r) >>> 0;
    }

    let wasm, epoch = 0, lastFrame = -1, revision = 0, pointer = null;
    let ctx = null, bus = null, adapter = null, muted = false;
    const controls = arcadeControls(screen, () => wasm ? wasm._casibari_home_state() : -1,
        () => { release(); unlock(); return wasm._casibari_toggle_home(); });

    function picture(now) {
        wasm._casibari_step(now - epoch);
        controls.update();
        const count = wasm._casibari_frames();
        if (count !== lastFrame) {
            lastFrame = count;
            const start = wasm._casibari_pixels() >>> 1;
            const pixels = wasm.HEAPU16.subarray(start, start + W * H);
            for (let i = 0; i < rgba.length; i++) rgba[i] = colors[pixels[i]];
            gfx.putImageData(frame, 0, 0);
        }
        if (revision !== wasm._casibari_save_revision()) keep();
        requestAnimationFrame(picture);
    }

    // Best times stay in this browser. Without storage the game still works.
    function keep() {
        revision = wasm._casibari_save_revision();
        const at = wasm._casibari_save_data();
        try { localStorage.setItem(SAVE, btoa(String.fromCharCode(...wasm.HEAPU8.subarray(at, at + wasm._casibari_save_size())))); }
        catch (_) {}
    }

    function restore() {
        try {
            const text = atob(localStorage.getItem(SAVE) || "");
            if (!text || text.length > 256) return;
            wasm.HEAPU8.set(Uint8Array.from(text, c => c.charCodeAt(0)), wasm._casibari_save_buffer());
            wasm._casibari_save_load(text.length);
        } catch (_) {}
        revision = wasm._casibari_save_revision();
    }

    // Browsers allow sound only after a real press, so every press tries.
    function unlock() {
        if (!wasm) return;
        try {
            if (!ctx) {
                const AC = globalThis.AudioContext || globalThis.webkitAudioContext;
                try { if (navigator.audioSession) navigator.audioSession.type = "playback"; } catch (_) {}
                ctx = new AC();
                bus = ctx.createGain();
                bus.gain.value = muted ? 0 : 1;
                bus.connect(ctx.destination);
                adapter = new PCMDirect(ctx, bus, () => {
                    const at = wasm._casibari_pcm() >>> 1;
                    return wasm.HEAP16.subarray(at, at + BLOCK * 2);
                });
                adapter.prime();
                setInterval(() => { if (!document.hidden) adapter.pump(); }, 12);
            }
            if (ctx.state !== "running") ctx.resume().catch(() => {});
        } catch (_) { /* No sound here; the game goes on. */ }
    }

    // The key pressed last decides the direction.
    const WAYS = {ArrowUp: [0, -1], ArrowRight: [1, 0], ArrowDown: [0, 1], ArrowLeft: [-1, 0],
        KeyW: [0, -1], KeyD: [1, 0], KeyS: [0, 1], KeyA: [-1, 0]};
    const PRESSES = {Enter: 0, NumpadEnter: 0, Space: 0, KeyB: 0, Escape: 1, KeyM: 1, KeyR: 2};
    const down = [];

    function axes() {
        const key = down[down.length - 1], way = WAYS[key] || [0, 0];
        const bite = !!key && key.startsWith("Key");
        wasm._casibari_axes(...(bite ? [0, 0, ...way] : [...way, 0, 0]));
    }

    addEventListener("keydown", e => {
        if (!wasm || e.ctrlKey || e.metaKey || e.altKey || e.target === soundButton) return;
        if (!(e.code in WAYS) && !(e.code in PRESSES)) return;
        e.preventDefault();
        unlock();
        if (e.repeat) return;
        if (e.code in PRESSES) { wasm._casibari_press(PRESSES[e.code]); return; }
        down.push(e.code);
        axes();
    });
    addEventListener("keyup", e => {
        const at = down.indexOf(e.code);
        if (at < 0) return;
        down.splice(at, 1);
        axes();
    });

    function release() {
        down.length = 0;
        pointer = biter = null;
        if (wasm) { axes(); wasm._casibari_bite(0); wasm._casibari_cancel(); }
    }
    addEventListener("blur", release);

    function spot(e) {
        const r = screen.getBoundingClientRect();
        return [Math.floor((e.clientX - r.left) * W / r.width), Math.floor((e.clientY - r.top) * H / r.height)];
    }
    function place(e, pressed) { wasm._casibari_touch(...spot(e), pressed ? 1 : 0); }

    // One thumb can hold the Hap button while the other one steers.
    let biter = null;
    screen.addEventListener("pointerdown", e => {
        if (!wasm) return;
        e.preventDefault();
        screen.focus();
        if (wasm._casibari_home_state() === 0 && biter === null && wasm._casibari_on_bite(...spot(e))) {
            biter = e.pointerId;
            screen.setPointerCapture(biter);
            wasm._casibari_bite(1);
            return;
        }
        if (pointer !== null) return;
        pointer = e.pointerId;
        screen.setPointerCapture(pointer);
        place(e, true);
    });
    screen.addEventListener("pointermove", e => { if (wasm && e.pointerId === pointer) place(e, true); });
    screen.addEventListener("pointerup", e => {
        if (wasm && e.pointerId === biter) { biter = null; wasm._casibari_bite(0); unlock(); return; }
        if (!wasm || e.pointerId !== pointer) return;
        place(e, false);
        pointer = null;
        unlock();
    });
    screen.addEventListener("pointercancel", release);
    screen.addEventListener("click", unlock);
    screen.addEventListener("contextmenu", e => e.preventDefault());

    soundButton.addEventListener("click", () => {
        muted = !muted;
        unlock();
        if (bus) bus.gain.value = muted ? 0 : 1;
        soundButton.textContent = muted ? "Geluid uit" : "Geluid aan";
        soundButton.setAttribute("aria-pressed", String(!muted));
    });
    document.addEventListener("visibilitychange", () => {
        if (document.hidden) { release(); if (ctx) ctx.suspend().catch(() => {}); }
        else if (ctx) ctx.resume().catch(() => {});
    });

    // Read-only evidence for the browser test.
    globalThis.casibari = {state: () => wasm ? {ready: !!wasm._casibari_ready(), home: wasm._casibari_home_state(), view: wasm._casibari_view(), level: wasm._casibari_level(),
        status: wasm._casibari_status(), gold: wasm._casibari_gold(), tick: wasm._casibari_tick(), x: wasm._casibari_x(), y: wasm._casibari_y(), biting: biter !== null,
        best: wasm._casibari_best(0), frames: wasm._casibari_frames(), audio: ctx ? ctx.state : "locked"} : null};

    createCasibari().then(module => {
        wasm = module;
        restore();
        epoch = performance.now();
        if (!wasm._casibari_start()) throw Error("PocketOS start niet op");
        status.textContent = "";
        screen.focus();
        requestAnimationFrame(picture);
    }).catch(e => { wasm = null; status.textContent = "Het spel start niet: " + (e.message || e); });
})();
