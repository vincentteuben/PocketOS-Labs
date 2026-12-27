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
    let directAdapter = null, directTimer = null;
    let underruns = 0, blocks = 0, nativePeak = 0, lastPull = 0, lastStatus = 0, graphSince = 0;
    const audioButton = document.getElementById("audio"), routeButton = document.getElementById("route");
    const media = document.getElementById("mediaOutput");
    const show = text => { status.textContent = text; };
    const deviceStatus = document.getElementById("deviceStatus");
    const microphoneButton = document.getElementById("microphone");
    const showDevice = text => { deviceStatus.textContent = text; };
    const PROJECT = 0, SAMPLE = 1;
    const storageKeys = ["pocketos.riddim-studio.project.v1", "pocketos.riddim-studio.sample.v1",
        ...[2,3,4,5,6].map(n => "pocketos.riddim-studio.project.slot" + n + ".v1")];
    const slots = storageKeys.map((_, i) => i);
    const versions = slots.map(() => 0), importGeneration = slots.map(() => 0);
    const projectIndex = () => wasm?._riddim_project_slot?.() ?? 0;
    const projectSlot = () => projectIndex() ? projectIndex() + 1 : PROJECT;
    let pendingProjectSlot = null, displayedProjectSlot = -1;
    let micStream = null, micSource = null, micProcessor = null, micSink = null, micContext = null;
    let micPending = false, micAttached = false, micGeneration = 0;

    function picture(now) {
        if (wasm) {
            wasm._riddim_step(now - epoch);
            serviceFiles();
            const p = projectIndex() + 1;
            if (p !== displayedProjectSlot) {
                displayedProjectSlot = p;
                document.getElementById("importProject").textContent = "Import project → slot " + p;
                document.getElementById("exportProject").textContent = "Export project · slot " + p;
            }
            serviceMicrophone();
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
            await current.audioWorklet.addModule("pcm-worklet.js?v=studio1");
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

    function unlock(retry = false) {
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
            // Use the same verified buffer-source path on every browser.
            // AudioWorklet remains a fallback if buffer creation is unavailable.
            if (!driver) {
                try { direct(); }
                catch (e) {
                    if (ctx.audioWorklet) void worklet();
                    else throw e;
                }
            } else if (retry && driver === "worklet" &&
                (!lastPull || performance.now() - lastPull > 1500)) {
                direct();
            }
            if (directAdapter && ctx.state !== "running") directAdapter.prime();
            audioStatus();
        } catch (e) { show(e.message || "Audio unavailable · tap Enable audio"); }
    }

    // Virtual device file slots: native storage owns the bytes; the browser
    // persists bounded copies locally and moves explicit user-selected files.
    function fileBytes(slot) {
        const size = wasm._riddim_file_size(slot);
        if (!size) return new Uint8Array();
        const start = wasm._riddim_file_data(slot);
        return wasm.HEAPU8.slice(start, start + size);
    }

    function stageFile(slot, bytes) {
        if (!bytes.length || bytes.length > wasm._riddim_file_capacity(slot)) return false;
        wasm.HEAPU8.set(bytes, wasm._riddim_file_buffer());
        return !!wasm._riddim_file_import(slot, bytes.length);
    }

    function persistFile(slot) {
        versions[slot] = wasm._riddim_file_revision(slot);
        try {
            const bytes = fileBytes(slot);
            let binary = "";
            for (let begin = 0; begin < bytes.length; begin += 16384)
                binary += String.fromCharCode(...bytes.subarray(begin, begin + 16384));
            localStorage.setItem(storageKeys[slot], btoa(binary));
            return true;
        } catch (_) {
            // Some private/iPad containers block or limit browser storage.
            // The native memory slot remains valid; export is still possible.
            return false;
        }
    }

    function restoreFiles() {
        let count = 0, failed = false;
        for (const slot of slots) {
            try {
                const encoded = localStorage.getItem(storageKeys[slot]);
                if (!encoded) continue;
                if (encoded.length > Math.ceil(wasm._riddim_file_capacity(slot) / 3) * 4) {
                    failed = true;
                    continue;
                }
                const binary = atob(encoded), bytes = new Uint8Array(binary.length);
                for (let i = 0; i < bytes.length; i++) bytes[i] = binary.charCodeAt(i);
                if (!stageFile(slot, bytes)) { failed = true; continue; }
                versions[slot] = wasm._riddim_file_revision(slot);
                count++;
            } catch (_) { failed = true; }
        }
        if (failed) showDevice("Local storage unavailable or file invalid · import/export a backup.");
        else if (count) showDevice("Device files restored · native OPEN SLOT / LOAD WAV.");
    }

    function serviceFiles() {
        for (const slot of slots) {
            if (versions[slot] === wasm._riddim_file_revision(slot)) continue;
            const durable = persistFile(slot);
            showDevice(durable ? "Device file saved locally · export a project backup any time."
                : "File held in memory only · browser storage failed · export a project backup.");
        }
    }

    async function importFile(slot, input) {
        const f = input.files?.[0];
        input.value = "";
        if (!f || !wasm) return;
        const generation = ++importGeneration[slot];
        const allowed = slot !== SAMPLE ? /\.project$/i : /\.wav(e)?$/i;
        if (!allowed.test(f.name) || !f.size || f.size > wasm._riddim_file_capacity(slot)) {
            showDevice(slot !== SAMPLE ? "Choose a bounded .project file."
                : "Choose PCM16 .wav, mono/stereo, max 32768 samples (66 KB file)." );
            return;
        }
        try {
            const bytes = new Uint8Array(await f.arrayBuffer());
            if (generation !== importGeneration[slot]) return;
            if (!stageFile(slot, bytes)) throw Error("File exceeds virtual device capacity");
            const durable = persistFile(slot);
            const next = slot !== SAMPLE ? "Open PROJECT → select slot " + (slot || 1) + " → OPEN SLOT" : "Open SAMPLER → LOAD WAV";
            showDevice((durable ? "File imported locally. " : "File imported in memory only. ") + next + " to validate and load.");
        } catch (e) {
            if (generation === importGeneration[slot]) showDevice(e.message || "Device file import failed");
        }
    }

    function exportFile(slot, event) {
        if (!wasm) { event.preventDefault(); return; }
        const bytes = fileBytes(slot);
        if (!bytes.length) {
            event.preventDefault();
            showDevice(slot !== SAMPLE ? "Save a project in native PROJECT before exporting."
                : "No staged WAV file. Import WAV or save a project to export a recorded sample with the song.");
            return;
        }
        const url = URL.createObjectURL(new Blob([bytes], {type:slot !== SAMPLE ? "application/octet-stream" : "audio/wav"}));
        // Let the user's trusted tap follow a real download link. Do not
        // synthesize a click on a temporary anchor that WebKit may discard.
        const a = event.currentTarget;
        a.href = url;
        // RV2P encodes the song title immediately after the 20-byte header.
        // Never trust a filename from imported bytes: restrict to safe ASCII.
        let name = "riddim-v2";
        if (bytes.length > 21 && bytes[0]===82 && bytes[1]===86 && bytes[2]===50 && bytes[3]===80 &&
            bytes[20] > 0 && bytes[20] < 48 && 21+bytes[20] <= bytes.length) {
            const title = String.fromCharCode(...bytes.subarray(21,21+bytes[20]))
                .toLowerCase().replace(/[^a-z0-9]+/g,"-").replace(/^-+|-+$/g,"");
            if(title && title !== "riddim") name = title;
        }
        a.download = slot !== SAMPLE ? name + ".project" : "riddim-sample.wav";
        setTimeout(() => URL.revokeObjectURL(url), 60000);
        showDevice(slot !== SAMPLE ? "Project export requested · keep the downloaded .project as backup."
            : "WAV export requested · keep the downloaded file as backup.");
    }

    document.getElementById("importProject").onclick = () => {
        pendingProjectSlot = projectSlot();
        document.getElementById("projectFile").click();
    };
    document.getElementById("importSample").onclick = () => document.getElementById("sampleFile").click();
    document.getElementById("projectFile").onchange = e => {
        const slot = pendingProjectSlot ?? projectSlot();
        pendingProjectSlot = null;
        void importFile(slot, e.target);
    };
    document.getElementById("sampleFile").onchange = e => void importFile(SAMPLE, e.target);
    document.getElementById("exportProject").onclick = event => exportFile(projectSlot(), event);
    document.getElementById("exportSample").onclick = event => exportFile(SAMPLE, event);

    // Explicit, local microphone permission. Browser input is never mixed
    // into the Audio 3 playback bus. Native Record alone attaches delivery.
    function releaseMicrophone(message) {
        ++micGeneration;
        micPending = false;
        const input = micStream;
        micStream = null;
        micAttached = false;
        if (wasm) wasm._riddim_capture_enable(0);
        if (micProcessor) {
            micProcessor.onaudioprocess = null;
            micProcessor.disconnect();
        }
        if (micSource) micSource.disconnect();
        if (micSink) micSink.disconnect();
        micProcessor = micSource = micSink = micContext = null;
        if (input) for (const track of input.getTracks()) track.stop();
        try { if (navigator.audioSession) navigator.audioSession.type = "playback"; }
        catch (_) {}
        microphoneButton.textContent = "Enable microphone";
        if (message) showDevice(message);
    }

    function serviceMicrophone() {
        if (!micStream) return;
        if (ctx !== micContext || ctx.state === "closed") {
            releaseMicrophone("Microphone released · enable again to record.");
            return;
        }
        const active = !!wasm._riddim_capture_active();
        if (active && !micAttached) {
            micAttached = true;
            for (const track of micStream.getAudioTracks()) track.enabled = true;
            microphoneButton.textContent = "Cancel microphone";
            showDevice("Microphone recording · STOP REC in native Sampler to finish.");
        } else if (!active && micAttached) {
            releaseMicrophone("Recording finished · microphone released.");
        }
    }

    async function enableMicrophone() {
        if (!wasm) return;
        if (micStream || micPending) { releaseMicrophone("Microphone released."); return; }
        if (!navigator.mediaDevices?.getUserMedia) {
            showDevice("Microphone unavailable here · try Safari on HTTPS.");
            return;
        }
        // Unlock in the same trusted gesture as the microphone request.
        unlock(true);
        if (!ctx || !ctx.createScriptProcessor || !ctx.createMediaStreamSource) {
            showDevice("Microphone PCM capture unavailable in this browser.");
            return;
        }
        const generation = ++micGeneration;
        micPending = true;
        microphoneButton.textContent = "Cancel microphone";
        showDevice("Requesting microphone permission…");
        try { if (navigator.audioSession) navigator.audioSession.type = "play-and-record"; }
        catch (_) {}
        let input;
        try {
            input = await navigator.mediaDevices.getUserMedia({video:false,audio:{channelCount:1,
                echoCancellation:false,noiseSuppression:false,autoGainControl:false}});
            if (generation !== micGeneration || document.hidden) {
                for (const track of input.getTracks()) track.stop();
                if (generation === micGeneration) releaseMicrophone("Microphone released.");
                return;
            }
            // Microphone is armed, but no samples are consumed before Record.
            micStream = input;
            for (const track of input.getAudioTracks()) {
                track.enabled = false;
                track.onended = () => {
                    if (micStream === input) releaseMicrophone("Microphone permission or device disconnected.");
                };
            }
            micContext = ctx;
            micSource = ctx.createMediaStreamSource(input);
            micProcessor = ctx.createScriptProcessor(1024, 1, 1);
            // A silent sink keeps the input graph active without monitor output.
            micSink = typeof GainNode === "function" ? new GainNode(ctx, {gain:0}) : ctx.createGain();
            micSink.gain.value = 0;
            micProcessor.onaudioprocess = event => {
                for (let i = 0; i < event.outputBuffer.numberOfChannels; i++) event.outputBuffer.getChannelData(i).fill(0);
                if (micStream !== input || !wasm._riddim_capture_active()) return;
                const floats = event.inputBuffer.getChannelData(0);
                const rate = Math.round(event.inputBuffer.sampleRate);
                const start = wasm._riddim_capture_buffer() >>> 1;
                const capacity = wasm._riddim_capture_capacity();
                for (let offset = 0; offset < floats.length; offset += capacity) {
                    const size = Math.min(capacity, floats.length - offset);
                    const target = wasm.HEAP16.subarray(start, start + size);
                    for (let j = 0; j < size; j++) {
                        const value = Math.max(-1, Math.min(1, floats[offset+j] || 0));
                        target[j] = Math.round(value * (value < 0 ? 32768 : 32767));
                    }
                    if (!wasm._riddim_capture_feed(size, rate)) break;
                }
            };
            micSource.connect(micProcessor);
            micProcessor.connect(micSink);
            micSink.connect(ctx.destination);
            micPending = false;
            wasm._riddim_capture_enable(1);
            microphoneButton.textContent = "Disable microphone";
            showDevice("Microphone ready · open SAMPLER and tap RECORD.");
        } catch (_) {
            if (generation === micGeneration) {
                if (input && input !== micStream) for (const track of input.getTracks()) track.stop();
                releaseMicrophone("Microphone permission denied or unavailable · check browser settings.");
            }
        }
    }

    microphoneButton.addEventListener("click", () => void enableMicrophone());
    window.addEventListener("pagehide", () => { if (micStream || micPending) releaseMicrophone(); });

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
            unlock();
        }
    });
    screen.addEventListener("touchend", () => unlock(), {passive:true});
    screen.addEventListener("click", () => unlock());
    screen.addEventListener("pointercancel", () => {
        if (wasm) wasm._riddim_cancel();
        pointer = null;
    });
    document.addEventListener("visibilitychange", () => {
        // No sample-clock advancement in a suspended tab, no runaway queue.
        if (document.hidden && (micStream || micPending)) releaseMicrophone("Microphone released when tab was hidden.");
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
            audioState:ctx?.state || "locked", driver, output, nativePeak,
            projectSlot:projectIndex(), bpm:wasm._riddim_bpm?.(), patterns:wasm._riddim_patterns?.(),
            projectBytes:wasm._riddim_file_size(projectSlot()), projectRevision:wasm._riddim_file_revision(projectSlot()),
            sampleBytes:wasm._riddim_file_size(SAMPLE), sampleRevision:wasm._riddim_file_revision(SAMPLE),
            captureEnabled:!!wasm._riddim_capture_enabled(), captureActive:!!wasm._riddim_capture_active(),
            captureFrames:wasm._riddim_capture_frames(), micArmed:!!micStream} : null,
        value: (track,param) => wasm?._riddim_value(track,param),
        preset: track => wasm?._riddim_preset(track),
        steps: track => wasm?._riddim_steps(track)
    };

    createRiddim().then(module => {
        wasm = module;
        epoch = performance.now();
        restoreFiles();
        if (!wasm._riddim_start()) throw Error("Native Core failed to boot");
        show("Tap PLAY or Enable audio");
        requestAnimationFrame(picture);
    }).catch(e => show(e.message || "Native WASM unavailable"));
})();
