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

    let wasm, epoch, lastFrame = -1, pointer = null, ctx, node, audioPending = false;
    let underruns = 0, blocks = 0;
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
        requestAnimationFrame(picture);
    }

    function pump(port) {
        // Copy each borrowed <=256-frame native block before the next pull.
        // FIFO ownership transfers to the worklet; cap at four blocks/request.
        const data = new Int16Array(BLOCK * 2 * 4);
        for (let b = 0; b < 4; b++) {
            const ptr = wasm._riddim_pcm() >>> 1;
            data.set(wasm.HEAP16.subarray(ptr, ptr + BLOCK * 2), b * BLOCK * 2);
            blocks++;
        }
        port.postMessage(data, [data.buffer]);
    }

    async function unlock() {
        if (!wasm || audioPending) return;
        if (ctx && node) {
            await ctx.resume().catch(() => {});
            return;
        }
        audioPending = true;
        try {
            const AC = globalThis.AudioContext || globalThis.webkitAudioContext;
            if (!AC) throw Error("Web Audio unavailable");
            ctx = new AC();
            // Safari requires resume from the user's direct pointer gesture.
            await ctx.resume();
            if (!ctx.audioWorklet) throw Error("AudioWorklet requires HTTPS");
            await ctx.audioWorklet.addModule("pcm-worklet.js");
            node = new AudioWorkletNode(ctx, "pocketos-pcm", {numberOfInputs:0, numberOfOutputs:1, outputChannelCount:[2]});
            node.port.onmessage = ({data}) => {
                if (data.need !== 1024 || !wasm) return;
                underruns = data.underruns;
                pump(node.port);
            };
            node.onprocessorerror = () => show("Audio device error — reload to restart");
            node.connect(ctx.destination);
            show("Audio ready · native PCM");
        } catch (e) {
            show(e.message || "Audio unavailable");
            if (ctx) await ctx.close().catch(() => {});
            ctx = node = null;
        } finally { audioPending = false; }
    }

    function place(ev, down) {
        const r = screen.getBoundingClientRect();
        const x = Math.max(0, Math.min(W-1, Math.floor((ev.clientX-r.left)*W/r.width)));
        const y = Math.max(0, Math.min(H-1, Math.floor((ev.clientY-r.top)*H/r.height)));
        wasm._riddim_touch(x,y,down ? 1 : 0);
    }

    screen.addEventListener("pointerdown", ev => {
        if (!wasm || pointer !== null) return;
        ev.preventDefault();
        pointer = ev.pointerId;
        screen.setPointerCapture(pointer);
        void unlock();
        place(ev,true);
    });
    screen.addEventListener("pointermove", ev => {
        if (wasm && pointer === ev.pointerId) place(ev,true);
    });
    screen.addEventListener("pointerup", ev => {
        if (wasm && pointer === ev.pointerId) {
            place(ev,false);
            pointer = null;
        }
    });
    screen.addEventListener("pointercancel", () => {
        if (wasm) wasm._riddim_cancel();
        pointer = null;
    });
    document.addEventListener("visibilitychange", () => {
        // No sample-clock advancement in a suspended tab, no runaway queue.
        if (document.hidden && ctx) ctx.suspend().catch(() => {});
        else if (ctx) ctx.resume().catch(() => show("Tap screen to restore audio"));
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
            view:wasm._riddim_view(), frames:wasm._riddim_frames(), blocks, underruns} : null,
        value: (track,param) => wasm?._riddim_value(track,param),
        preset: track => wasm?._riddim_preset(track),
        steps: track => wasm?._riddim_steps(track)
    };

    createRiddim().then(module => {
        wasm = module;
        epoch = performance.now();
        if (!wasm._riddim_start()) throw Error("Native Core failed to boot");
        show("Tap screen to enable audio");
        requestAnimationFrame(picture);
    }).catch(e => show(e.message || "Native WASM unavailable"));
})();
