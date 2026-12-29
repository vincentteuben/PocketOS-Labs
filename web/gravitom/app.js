"use strict";
(() => {
    const $ = id => document.getElementById(id);
    const screen = $("screen"), status = $("status"), soundButton = $("sound");
    const W = screen.width, H = screen.height, BLOCK = 256, SAVE = "pocketos.gravitom.save.v2";
    const gfx = screen.getContext("2d", {alpha: false});
    const frame = gfx.createImageData(W, H), rgba = new Uint32Array(frame.data.buffer);
    const colors = new Uint32Array(65536);
    for (let i = 0; i < colors.length; i++) {
        const r = Math.round((i >> 11 & 31) * 255 / 31), g = Math.round((i >> 5 & 63) * 255 / 63), b = Math.round((i & 31) * 255 / 31);
        colors[i] = (0xff000000 | b << 16 | g << 8 | r) >>> 0;
    }

    let wasm, epoch = 0, lastFrame = -1, revision = 0, pointer = null;
    let ctx = null, bus = null, adapter = null, muted = false;
    const held = new Set(), pending = new Set();
    const axisKeys = new Set(["ArrowLeft","ArrowRight","ArrowUp","ArrowDown","KeyA","KeyD","KeyW","KeyS","Minus","Equal","NumpadSubtract","NumpadAdd","KeyQ","KeyE","KeyI","KeyK"]);
    function syncAxes() {
        const has = (...codes) => Number(codes.some(c => held.has(c) || pending.has(c)));
        wasm._gravitom_axes(has("ArrowRight","KeyD")-has("ArrowLeft","KeyA"),
            has("ArrowDown","KeyS")-has("ArrowUp","KeyW"),0,
            has("Equal","NumpadAdd","KeyE","KeyK")-has("Minus","NumpadSubtract","KeyQ","KeyI"));
    }
    const controls = arcadeControls(screen, () => wasm ? wasm._gravitom_home_state() : -1,
        () => { release(); unlock(); return wasm._gravitom_toggle_home(); });

    function picture(now) {
        syncAxes();
        wasm._gravitom_step(now - epoch);
        // Keep even a very short key tap through one native input poll.
        pending.clear();
        controls.update();
        const count = wasm._gravitom_frames();
        if (count !== lastFrame) {
            lastFrame = count;
            const start = wasm._gravitom_pixels() >>> 1;
            const pixels = wasm.HEAPU16.subarray(start, start + W * H);
            for (let i = 0; i < rgba.length; i++) rgba[i] = colors[pixels[i]];
            gfx.putImageData(frame, 0, 0);
        }
        if (revision !== wasm._gravitom_save_revision()) keep();
        requestAnimationFrame(picture);
    }

    // Best scores stay in this browser. Without storage the game still works.
    function keep() {
        revision = wasm._gravitom_save_revision();
        const at = wasm._gravitom_save_data();
        try { localStorage.setItem(SAVE, btoa(String.fromCharCode(...wasm.HEAPU8.subarray(at, at + wasm._gravitom_save_size())))); }
        catch (_) {}
    }

    function restore() {
        try {
            const text = atob(localStorage.getItem(SAVE) || "");
            if (!text || text.length > 256) return;
            wasm.HEAPU8.set(Uint8Array.from(text, c => c.charCodeAt(0)), wasm._gravitom_save_buffer());
            wasm._gravitom_save_load(text.length);
        } catch (_) {}
        revision = wasm._gravitom_save_revision();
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
                    const at = wasm._gravitom_pcm() >>> 1;
                    return wasm.HEAP16.subarray(at, at + BLOCK * 2);
                });
                adapter.prime();
                setInterval(() => { if (!document.hidden) adapter.pump(); }, 12);
            }
            if (ctx.state !== "running") ctx.resume().catch(() => {});
        } catch (_) { /* No sound here; the game goes on. */ }
    }

    function release() {
        pointer = null; held.clear(); pending.clear();
        if (wasm) { wasm._gravitom_cancel(); syncAxes(); }
    }
    addEventListener("blur", release);
    addEventListener("keydown", e => {
        if (!wasm || e.ctrlKey || e.metaKey || e.altKey || e.target?.tagName==="INPUT") return;
        const code = e.code;
        if (axisKeys.has(code)) {
            e.preventDefault(); unlock(); held.add(code); pending.add(code); return;
        }
        if (!["Escape","KeyH","Space","Enter","KeyT","KeyR","KeyM","KeyF"].includes(code)) return;
        e.preventDefault();
        if (e.repeat) return;
        unlock();
        if (code==="Escape" || code==="KeyH") { release(); wasm._gravitom_toggle_home(); }
        else if (code==="KeyM") soundButton.click();
        else if (code==="KeyF") $("arcade-fullscreen")?.click();
        else if (wasm._gravitom_home_state()===1) {
            if (code==="Space" || code==="Enter") wasm._gravitom_toggle_home();
        } else wasm._gravitom_press(code==="KeyR"?2:code==="KeyT"?1:0);
    });
    addEventListener("keyup", e => {
        if (axisKeys.has(e.code)) { e.preventDefault(); held.delete(e.code); }
    });

    function spot(e) {
        const r = screen.getBoundingClientRect();
        return [Math.floor((e.clientX - r.left) * W / r.width), Math.floor((e.clientY - r.top) * H / r.height)];
    }
    function place(e, pressed) { wasm._gravitom_touch(...spot(e), pressed ? 1 : 0); }

    screen.addEventListener("pointerdown", e => {
        if (!wasm || pointer !== null) return;
        e.preventDefault(); unlock(); screen.focus();
        pointer = e.pointerId; screen.setPointerCapture(pointer); place(e,true);
    });
    screen.addEventListener("pointermove", e => { if(wasm && e.pointerId===pointer) place(e,true); });
    screen.addEventListener("pointerup", e => {
        if (!wasm || e.pointerId!==pointer) return;
        place(e,false); pointer=null; unlock();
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
    globalThis.gravitom = {state: () => wasm ? {
        ready: !!wasm._gravitom_ready(), home:wasm._gravitom_home_state(), mode:wasm._gravitom_mode(),
        aimPhase:wasm._gravitom_aim_phase(), target:wasm._gravitom_target(), flips:wasm._gravitom_flips(),
        camera:wasm._gravitom_camera(), resultCamera:wasm._gravitom_result_camera(),
        overviewYaw:wasm._gravitom_overview_yaw(), overviewTilt:wasm._gravitom_overview_tilt(),
        focusError:wasm._gravitom_camera_focus_error(), yaw:wasm._gravitom_yaw(), pitch:wasm._gravitom_pitch(), force:wasm._gravitom_force(),
        ticks:wasm._gravitom_ticks(), score:wasm._gravitom_score(), best:wasm._gravitom_best(),
        replaying:!!wasm._gravitom_replaying(), replayScore:wasm._gravitom_replay_score(), celebrations:wasm._gravitom_record_celebrations(),
        hits:wasm._gravitom_hits(), stairHits:wasm._gravitom_stair_hits(), stairSteps:wasm._gravitom_stair_steps(),
        stairBreaks:wasm._gravitom_stair_breaks(), groundScore:wasm._gravitom_ground_score(), frames:wasm._gravitom_frames(), audio:ctx?ctx.state:"locked"} : null};
    createGravitom().then(module => {
        wasm = module;
        restore();
        epoch = performance.now();
        if (!wasm._gravitom_start()) throw Error("PocketOS start niet op");
        status.textContent = "";
        screen.focus();
        requestAnimationFrame(picture);
    }).catch(e => { wasm = null; status.textContent = "Het spel start niet: " + (e.message || e); });
})();
