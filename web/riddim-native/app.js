"use strict";
(() => {
    const screen = document.getElementById("screen"), status = document.getElementById("status");
    const W = screen.width, H = screen.height, BLOCK = 256;
    const gfx = screen.getContext("2d", {alpha:false});
    const frame = gfx.createImageData(W, H), rgba = new Uint32Array(frame.data.buffer);
    const colors = new Uint32Array(65536);
    for (let i = 0; i < colors.length; i++) {
        const r = Math.round(((i>>11)&31)*255/31), g = Math.round(((i>>5)&63)*255/63), b = Math.round((i&31)*255/31);
        colors[i] = (0xff000000 | b<<16 | g<<8 | r) >>> 0;
    }

    let wasm, epoch, lastFrame = -1, pointer = null, ctx, node, bus, mediaDestination;
    let audioPending = false, driver = "", output = "speaker";
    let directAdapter = null, directTimer = null, preferTouch = false;
    let underruns = 0, blocks = 0, nativePeak = 0, lastPull = 0, lastStatus = 0, graphSince = 0;
    const audioButton = document.getElementById("audio"), routeButton = document.getElementById("route");
    const media = document.getElementById("mediaOutput");
    const show = text => { status.textContent = text; };

    function picture(now) {
        if (wasm) {
            wasm._riddim_step(now - epoch);
            const count = wasm._riddim_frames();
            if (count !== lastFrame) {
                lastFrame = count;
                const pixels = wasm.HEAPU16.subarray(wasm._riddim_pixels() >>> 1, (wasm._riddim_pixels() >>> 1) + W*H);
                for (let i = 0; i < rgba.length; i++) rgba[i] = colors[pixels[i]];
                gfx.putImageData(frame, 0, 0);
            }
        }
        if (ctx && now - lastStatus >= 250) {
            lastStatus = now;
            audioStatus(now);
        }
        requestAnimationFrame(picture);
    }

    function pullBlock() {
        const ptr = wasm._riddim_pcm() >>> 1;
        const data = wasm.HEAP16.subarray(ptr, ptr + BLOCK * 2);
        // Diagnostics distinguish a live native stream from a locked device.
        let peak = 0;
        for (let i = 0; i < data.length; i++) peak = Math.max(peak, Math.abs(data[i]));
        nativePeak = Math.max(peak / 32768, nativePeak * .95);
        lastPull = performance.now();
        blocks++;
        return data;
    }

    function pump(port) {
        const data = new Int16Array(BLOCK * 2 * 4);
        for (let b = 0; b < 4; b++) data.set(pullBlock(), b * BLOCK * 2);
        port.postMessage(data, [data.buffer]);
    }

    function audioStatus(now = performance.now()) {
        if (!ctx || ctx.state === "closed") return;
        const active = ctx.state === "running" && lastPull && now - lastPull < 1500;
        audioButton.textContent = active ? "Audio enabled" : "Enable / retry audio";
        if (ctx.state !== "running") {
            show("Audio " + ctx.state + " · tap Enable audio");
        } else if (active) {
            const signal = nativePeak > .003 ? "PCM signal" : "PCM ready";
            show(signal + " · " + driver + " · " + Math.round(ctx.sampleRate / 1000 * 10) / 10 + " kHz · " + output);
        } else if (!audioPending && now - graphSince > 1500) {
            show("Audio stream stalled · tap Retry audio");
        } else show("Connecting native audio…");
    }

    function resume() {
        // Do not await resume(): on iOS a locked promise can remain pending
        // until a later genuine touchend/click. Every gesture can retry it.
        if (ctx && ctx.state !== "running") {
            try { Promise.resolve(ctx.resume()).catch(() => audioStatus()); }
            catch (_) { audioStatus(); }
        }
        if (output === "media" && media.paused) playMedia();
    }

    function direct() {
        // Use the ordinary AudioBufferSource route (also used by DOOM).
        // Exactly one driver consumes native PCM; the queue stays bounded.
        if (directAdapter) return;
        const adapter = new PCMDirect(ctx, bus, pullBlock);
        adapter.prime();
        if (node) {
            if (node.port) node.port.onmessage = null;
            node.disconnect();
            node = null;
        }
        directAdapter = adapter;
        driver = "buffer";
        graphSince = performance.now();
        const tick = () => {
            if (directAdapter !== adapter || document.hidden) return;
            try {
                adapter.pump();
                underruns = adapter.underruns;
            } catch (e) { show(e.message || "PCM buffer error"); }
        };
        tick();
        directTimer = setInterval(tick, 12);
    }

    async function worklet() {
        if (audioPending) return;
        audioPending = true;
        const current = ctx;
        try {
            await current.audioWorklet.addModule("pcm-worklet.js?v=audio3");
            if (current !== ctx || driver) return;
            const next = new AudioWorkletNode(current, "pocketos-pcm", {
                numberOfInputs:0, numberOfOutputs:1, outputChannelCount:[2]
            });
            next.port.onmessage = ({data}) => {
                if (node !== next || data.need !== 1024 || !wasm) return;
                underruns = data.underruns;
                pump(next.port);
            };
            next.onprocessorerror = () => {
                if (node === next) direct();
            };
            node = next;
            driver = "worklet";
            graphSince = performance.now();
            node.connect(bus);
        } catch (e) {
            if (current === ctx && !driver) {
                try { direct(); } catch (_) { show(e.message || "Audio unavailable"); }
            }
        } finally { audioPending = false; }
    }

    function speaker() {
        media.pause();
        bus.disconnect();
        bus.connect(ctx.destination);
        output = "speaker";
        routeButton.textContent = "Output: speaker";
    }

    function playMedia() {
        try {
            Promise.resolve(media.play()).catch(() => {
                if (output === "media") speaker();
            });
        } catch (_) { speaker(); }
    }

    function switchOutput() {
        unlock();
        if (!ctx || !bus) return;
        if (output === "media") { speaker(); return; }
        if (!ctx.createMediaStreamDestination) { show("Media output unavailable · speaker active"); return; }
        try {
            if (!mediaDestination) {
                mediaDestination = ctx.createMediaStreamDestination();
                media.srcObject = mediaDestination.stream;
                media.playsInline = true;
                media.muted = false;
                media.volume = 1;
            }
            bus.disconnect();
            bus.connect(mediaDestination);
            output = "media";
            routeButton.textContent = "Output: media";
            // Safari requires play() to be invoked within the same gesture.
            playMedia();
        } catch (_) { speaker(); }
    }

    function unlock(retry = false, touch = false) {
        preferTouch ||= touch;
        if (!wasm) return;
        try {
            if (!ctx || ctx.state === "closed") {
                const AC = globalThis.AudioContext || globalThis.webkitAudioContext;
                if (!AC) throw Error("Web Audio unavailable");
                // Same playback session policy as the working DOOM audio host.
                try { if (navigator.audioSession) navigator.audioSession.type = "playback"; }
                catch (_) {}
                if (directTimer !== null) clearInterval(directTimer);
                if (directAdapter) directAdapter.close();
                directTimer = directAdapter = null;
                driver = "";
                ctx = new AC();
                bus = ctx.createGain();
                bus.connect(ctx.destination);
                ctx.onstatechange = () => audioStatus();
                node = mediaDestination = null;
                graphSince = performance.now();
            }
            resume();
            // Touch input selects the normal Web Audio buffer-source route
            // even if a WebKit viewer misreports navigator.maxTouchPoints.
            if (!driver && (preferTouch || navigator.maxTouchPoints > 0 || !ctx.audioWorklet || retry)) {
                direct();
            } else if (!driver && ctx.audioWorklet) {
                void worklet();
            } else if (retry && driver === "worklet" &&
                (!lastPull || performance.now() - lastPull > 1500)) {
                direct();
            }
            if (directAdapter && ctx.state !== "running") directAdapter.prime();
            audioStatus();
        } catch (e) { show(e.message || "Audio unavailable · tap Enable audio"); }
    }

    audioButton.addEventListener("click", () => unlock(true));
    routeButton.addEventListener("click", switchOutput);

    function place(ev, down) {
        const r = screen.getBoundingClientRect();
        const x = Math.max(0, Math.min(W-1, Math.floor((ev.clientX-r.left)*W/r.width)));
        const y = Math.max(0, Math.min(H-1, Math.floor((ev.clientY-r.top)*H/r.height)));
        wasm._riddim_touch(x,y,down ? 1 : 0);
    }

    screen.addEventListener("pointerdown", ev => {
        if (!wasm || pointer !== null) return;
        ev.preventDefault();
        preferTouch ||= ev.pointerType === "touch";
        pointer = ev.pointerId;
        screen.setPointerCapture(pointer);
        place(ev,true);
    });
    screen.addEventListener("pointermove", ev => {
        if (wasm && pointer === ev.pointerId) place(ev,true);
    });
    screen.addEventListener("pointerup", ev => {
        if (wasm && pointer === ev.pointerId) {
            place(ev,false);
            pointer = null;
            // pointerdown on a touch screen is not Safari user activation.
            unlock(false, ev.pointerType === "touch");
        }
    });
    screen.addEventListener("touchend", () => unlock(false, true), {passive:true});
    screen.addEventListener("click", () => unlock());
    screen.addEventListener("pointercancel", () => {
        if (wasm) wasm._riddim_cancel();
        pointer = null;
    });
    document.addEventListener("visibilitychange", () => {
        // No sample-clock advancement in a suspended tab, no runaway queue.
        if (document.hidden && ctx?.state === "running") ctx.suspend().catch(() => {});
        else if (!document.hidden && ctx) resume();
    });

    document.getElementById("fullscreen").onclick = async () => {
        try {
            if (document.fullscreenElement) await document.exitFullscreen();
            else if (document.documentElement.requestFullscreen) await document.documentElement.requestFullscreen();
            else show("iPad: Share → Add to Home Screen for fullscreen");
        } catch { show("Use Add to Home Screen for fullscreen"); }
    };

    // Diagnostics are read-only; all UI input uses the native touch contract.
    globalThis.riddimNative = {
        state: () => wasm ? {ready:!!wasm._riddim_ready(), playing:!!wasm._riddim_playing(),
            step:wasm._riddim_playhead(), selected:wasm._riddim_selected(), tracks:wasm._riddim_tracks(),
            view:wasm._riddim_view(), frames:wasm._riddim_frames(), blocks, underruns,
            audioState:ctx?.state || "locked", driver, output, nativePeak} : null,
        value: (track,param) => wasm?._riddim_value(track,param),
        preset: track => wasm?._riddim_preset(track),
        steps: track => wasm?._riddim_steps(track)
    };

    createRiddim().then(module => {
        wasm = module;
        epoch = performance.now();
        if (!wasm._riddim_start()) throw Error("Native Core failed to boot");
        show("Tap PLAY or Enable audio");
        requestAnimationFrame(picture);
    }).catch(e => show(e.message || "Native WASM unavailable"));
})();
