// Page around the native game: shows its pixels, passes on fingers and keys,
// plays its PCM16 and keeps its progress in this browser. No game rules here.
(async function() {
    "use strict";
    const STORE = "yuana3d.save";
    // The picture has the shape of the window, lying down or standing up, and about 800,000 pixels.
    const bar = document.getElementById("arcade-controls").offsetHeight;
    const shape = Math.min(2.3, Math.max(1 / 2.3, innerWidth / Math.max(1, innerHeight - bar)));
    const even = value => Math.min(1280, Math.round(value / 8) * 8);
    const WIDTH = even(Math.sqrt(800000 * shape)), HEIGHT = even(WIDTH / shape);
    const canvas = document.getElementById("screen"), note = document.getElementById("note");
    canvas.width = WIDTH;
    canvas.height = HEIGHT;
    canvas.style.setProperty("--shape", WIDTH / HEIGHT);
    const pen = canvas.getContext("2d", { alpha: false });

    const say = text => {
        note.textContent = text;
        note.hidden = !text;
    };

    // Progress. A browser may refuse to keep anything; the game then tells so.
    const readKept = () => {
        try {
            const bytes = JSON.parse(localStorage.getItem(STORE));
            return Array.isArray(bytes) ? Uint8Array.from(bytes) : null;
        } catch (_) { return null; }
    };
    const keepFile = bytes => {
        try {
            localStorage.setItem(STORE, JSON.stringify([...bytes]));
            return true;
        } catch (_) { return false; }
    };

    let engine;
    const controls = arcadeControls(canvas, () => engine ? engine._yuana3d_home_state() : -1,
        () => { leave(); wakeSound(); return engine._yuana3d_toggle_home(); });
    const giveKept = () => {
        const kept = readKept();
        if (!kept || kept.length > 64) return;
        engine.HEAPU8.set(kept, engine._yuana3d_file_buffer());
        engine._yuana3d_file_set(kept.length);
    };
    try {
        engine = await createYuana3d({ keepFile });
        giveKept();
        if (!engine._yuana3d_start(WIDTH, HEIGHT)) throw new Error("PocketOS did not start");
    } catch (error) {
        console.error(error);
        say("Het spel kan hier niet starten. Probeer een andere browser.");
        return;
    }

    // The game may be open twice: show it what the other page has saved.
    window.addEventListener("storage", event => { if (event.key === STORE) giveKept(); });

    // Picture: RGB565 to the colours of the canvas.
    const image = pen.createImageData(WIDTH, HEIGHT), colours = new Uint32Array(image.data.buffer);
    const table = new Uint32Array(65536);
    for (let v = 0; v < 65536; v++) {
        const r = v >> 11, g = v >> 5 & 63, b = v & 31;
        table[v] = (255 << 24 | (b << 3 | b >> 2) << 16 | (g << 2 | g >> 4) << 8 | r << 3 | r >> 2) >>> 0;
    }
    let shown = -1;
    const paint = () => {
        const frame = engine._yuana3d_frames();
        if (frame === shown) return;
        shown = frame;
        const start = engine._yuana3d_pixels() >> 1, pixels = engine.HEAPU16.subarray(start, start + WIDTH * HEIGHT);
        for (let i = 0; i < pixels.length; i++) colours[i] = table[pixels[i]];
        pen.putImageData(image, 0, 0);
    };

    // Sound. A browser only allows it after a touch or a key.
    let audio = null, speaker = null;
    const wakeSound = () => {
        try {
            if (!audio) {
                const Context = window.AudioContext || window.webkitAudioContext;
                if (!Context) return;
                audio = new Context();
                speaker = new PCMDirect(audio, audio.destination, () => {
                    const start = engine._yuana3d_pcm() >> 1;
                    return engine.HEAP16.subarray(start, start + 512);
                });
                speaker.prime();
            }
            if (audio.state !== "running") audio.resume().catch(() => {});
        } catch (error) { console.warn("No sound:", error); }
    };
    setInterval(() => { if (speaker && !document.hidden) speaker.pump(); }, 15);

    // Fingers. Every finger has its own number.
    const fingers = new Map();
    let nextFinger = 1;
    const place = event => {
        const box = canvas.getBoundingClientRect();
        return [(event.clientX - box.left) * WIDTH / box.width | 0, (event.clientY - box.top) * HEIGHT / box.height | 0];
    };
    const lift = event => {
        const finger = fingers.get(event.pointerId);
        if (!finger) return;
        fingers.delete(event.pointerId);
        engine._yuana3d_finger(finger, ...place(event), 0);
    };
    canvas.addEventListener("pointerdown", event => {
        event.preventDefault();
        canvas.focus({ preventScroll: true });
        wakeSound();
        if (event.button > 0) return;
        try { canvas.setPointerCapture(event.pointerId); } catch (_) {}
        const finger = nextFinger++;
        fingers.set(event.pointerId, finger);
        engine._yuana3d_finger(finger, ...place(event), 1);
    });
    canvas.addEventListener("pointermove", event => {
        const finger = fingers.get(event.pointerId);
        if (finger) engine._yuana3d_finger(finger, ...place(event), 1);
    });
    for (const name of ["pointerup", "lostpointercapture"]) canvas.addEventListener(name, lift);
    // Safari only unlocks sound at the end of a touch.
    canvas.addEventListener("pointerup", wakeSound);
    canvas.addEventListener("contextmenu", event => event.preventDefault());

    // Keys as on a USB keyboard. Only the keys of the game are taken from the page.
    const KEYS = { ArrowRight: 79, ArrowLeft: 80, ArrowDown: 81, ArrowUp: 82, Space: 44, Enter: 40, Escape: 41,
        KeyA: 4, KeyD: 7, KeyE: 8, KeyF: 9, KeyQ: 20, KeyR: 21, KeyM: 16, KeyP: 19, KeyS: 22, KeyW: 26 };
    const key = down => event => {
        // A Mac tells nothing about keys that come up while Command is down.
        if (event.key === "Meta") for (const code of Object.values(KEYS)) engine._yuana3d_key(code, 0);
        const code = KEYS[event.code];
        if (!code || event.ctrlKey || event.metaKey || event.altKey) {
            if (code && !down) engine._yuana3d_key(code, 0);
            return;
        }
        event.preventDefault();
        if (down) wakeSound();
        if (!event.repeat) engine._yuana3d_key(code, down);
    };
    window.addEventListener("keydown", key(1));
    window.addEventListener("keyup", key(0));

    // Away from the page: let everything go. The game then pauses by itself.
    const leave = () => {
        fingers.clear();
        engine._yuana3d_let_go();
        if (audio && document.hidden) audio.suspend().catch(() => {});
    };
    window.addEventListener("blur", leave);
    canvas.addEventListener("pointercancel", leave);
    document.addEventListener("visibilitychange", () => {
        if (document.hidden) leave();
        else if (audio) audio.resume().catch(() => {});
    });

    // Gamepad: the standard buttons of a browser, in the order of the PocketOS contract.
    const PAD = [0, 1, 2, 3, 12, 13, 14, 15, 4, 5, 9, 8, 10, 11];
    let hadPad = false;
    const readPad = () => {
        let pad = null;
        try { pad = [...navigator.getGamepads()].find(one => one && one.connected && one.mapping === "standard"); } catch (_) {}
        if (!pad && !hadPad) return;
        hadPad = !!pad;
        const buttons = pad && document.hasFocus() ? PAD.reduce((sum, from, bit) => sum | (pad.buttons[from]?.pressed ? 1 << bit : 0), 0) : 0;
        // A browser counts down as positive, PocketOS counts up.
        const stick = axis => pad && document.hasFocus() ? Math.round((pad.axes[axis] || 0) * 32767) : 0;
        engine._yuana3d_pad(pad ? 1 : 0, buttons, stick(0), -stick(1), stick(2), -stick(3));
    };

    // A phone that is turned gets a picture of the other shape, but never in the middle of a run.
    let turned = false;
    matchMedia("(orientation: portrait)").addEventListener("change", () => { turned = !turned; });
    const turnAround = () => {
        const screen = engine._yuana3d_screen();
        if (turned && (screen === 0 || screen === 5) && !fingers.size) location.reload();
    };

    const start = performance.now();
    let stopped = false;
    const frame = time => {
        if (stopped) return;
        requestAnimationFrame(frame);
        try {
            readPad();
            engine._yuana3d_step(Math.max(0, time - start));
            controls.update();
            turnAround();
            paint();
        } catch (error) {
            stopped = true;
            console.error(error);
            say("Het spel is gestopt. Laad de pagina opnieuw.");
        }
    };
    say("");
    canvas.focus({ preventScroll: true });
    requestAnimationFrame(frame);

    // For the browser test.
    window.yuana3d = { engine, get audio() { return audio; }, get speaker() { return speaker; } };
})();
