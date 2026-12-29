// Page around the native game: shows its pixels, passes on fingers and keys,
// plays its PCM16, keeps its progress and carries packets to a friend. No game rules here.
(async function() {
    "use strict";
    const STORE = "hellyard.save";
    // The picture has the shape of the window, lying down or standing up, and about 560,000 pixels.
    // As one loose file there is no page with the other games to go back to.
    if (location.protocol === "file:") document.querySelector("#arcade-controls a").hidden = true;
    const bar = document.getElementById("arcade-controls").offsetHeight;
    const shape = Math.min(2.3, Math.max(1 / 2.3, innerWidth / Math.max(1, innerHeight - bar)));
    const even = value => Math.min(1280, Math.round(value / 8) * 8);
    const WIDTH = even(Math.sqrt(560000 * shape)), HEIGHT = even(WIDTH / shape);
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

    const FIGHT = 3; // Screen of the game, as in hellyard.h.
    let engine, link = null;
    const controls = arcadeControls(canvas, () => engine ? engine._hellyard_home_state() : -1,
        () => { leave(); wakeSound(); return engine._hellyard_toggle_home(); });
    const giveKept = () => {
        const kept = readKept();
        if (!kept || kept.length > 64) return;
        engine.HEAPU8.set(kept, engine._hellyard_file_buffer());
        engine._hellyard_file_set(kept.length);
    };
    // The yard is painted while PocketOS starts. A slow device begins earlier, and shows how far it is.
    let done = 0;
    // Or almost at once: a picture of the painted yard comes along. Only its upper 64 rows are left out.
    // Those are 32 squares, light or dark: together the number of the arena that it is a picture of.
    const PAINTS = 64;
    let yardGiven = false, fieldGiven = false, refinery = "";
    const layoutOf = picture => {
        const small = document.createElement("canvas");
        small.width = 32, small.height = 1;
        const brush = small.getContext("2d", { alpha: false });
        for (let i = 0; i < 32; i++) brush.drawImage(picture, i * PAINTS + 24, 24, 16, 16, i, 0, 1, 1);
        const colours = brush.getImageData(0, 0, 32, 1).data;
        let number = 0;
        for (let i = 0; i < 32; i++) if (colours[i * 4] > 127) number += 2 ** i;
        return number;
    };
    // The rows of a picture from `top` on, as RGB565, in parts. False when nobody waits for them anymore.
    const copy = async (picture, room, top, wanted) => {
        const w = picture.naturalWidth, h = picture.naturalHeight, sheet = document.createElement("canvas"), rows = 256;
        sheet.width = w, sheet.height = rows;
        const brush = sheet.getContext("2d", { alpha: false, willReadFrequently: true });
        for (let to = room >> 1; top < h; top += rows) {
            if (wanted) await new Promise(next => setTimeout(next));
            if (wanted && !wanted()) return false;
            const high = Math.min(rows, h - top);
            brush.drawImage(picture, 0, top, w, high, 0, 0, w, high);
            const from = new Uint32Array(brush.getImageData(0, 0, w, high).data.buffer), out = engine.HEAPU16;
            for (let i = 0; i < from.length; i++) out[to++] = from[i] << 8 & 0xf800 | from[i] >> 5 & 0x7e0 | from[i] >> 19 & 31;
        }
        return true;
    };
    const readYard = async () => {
        const picture = document.getElementById("yard");
        try {
            await picture.decode();
            refinery = picture.src; // To come back to it from another field.
            const room = engine._hellyard_take_yard(picture.naturalHeight, layoutOf(picture));
            if (room) yardGiven = await copy(picture, room, PAINTS);
        } catch (error) { console.warn("The yard is painted here:", error); }
        picture.remove();
    };
    // The other fields wait in the page as text, so that they cost nothing until somebody goes there.
    const pictureOf = async name => {
        const text = name === refinery ? "" : document.querySelector(`[data-picture="${name}"]`).textContent.trim(), picture = new Image();
        picture.src = text ? "data:image/webp;base64," + text : name;
        await picture.decode();
        return picture;
    };
    let answered = -1;
    const readField = async () => {
        const question = engine._hellyard_wanted_field(), wanted = () => engine._hellyard_wanted_field() === question;
        if (question < 0 || question === answered) return;
        answered = question, fieldGiven = false;
        try {
            // The sky of the refinery is in the game itself.
            const number = question & 15;
            const [yard, sky] = await Promise.all(number ? [pictureOf(`yard${number}.webp`), pictureOf(`sky${number}.webp`)] : [pictureOf(refinery)]);
            if (!wanted()) return;
            const room = engine._hellyard_take_yard(yard.naturalHeight, layoutOf(yard)), above = room && sky && engine._hellyard_take_sky(sky.naturalWidth, sky.naturalHeight);
            if (!room || sky && !above) throw new Error("the picture is of another field");
            if (await copy(yard, room, PAINTS, wanted) && (!sky || await copy(sky, above, 0, wanted)) && wanted()) engine._hellyard_gives_field(1), fieldGiven = true;
        } catch (error) {
            console.warn("This field is painted here:", error);
            if (wanted()) engine._hellyard_gives_field(0);
        }
    };
    const paintYard = async () => {
        await readYard();
        const from = performance.now();
        while (done < 100) {
            done = engine._hellyard_prepare(40);
            const spent = performance.now() - from, left = done ? spent * (100 - done) / done : Infinity;
            if (spent > 150 && left < 2000) return;
            say(`Loading the guns... ${done}%`);
            await new Promise(next => setTimeout(next));
        }
    };
    try {
        engine = await createHellyard({ keepFile, postPacket: bytes => link && link.send(bytes) });
        giveKept();
        await paintYard();
        if (!engine._hellyard_start(WIDTH, HEIGHT)) throw new Error("PocketOS did not start");
        engine._hellyard_expect_fields(1);
    } catch (error) {
        console.error(error);
        say("The game can not start here. Try another browser.");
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
        const frame = engine._hellyard_frames();
        if (frame === shown) return;
        shown = frame;
        const start = engine._hellyard_pixels() >> 1, pixels = engine.HEAPU16.subarray(start, start + WIDTH * HEIGHT);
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
                    const start = engine._hellyard_pcm() >> 1;
                    return engine.HEAP16.subarray(start, start + 512);
                });
                speaker.prime();
            }
            if (audio.state !== "running") audio.resume().catch(() => {});
        } catch (error) { console.warn("No sound:", error); }
    };
    setInterval(() => { if (speaker && !document.hidden) speaker.pump(); }, 15);

    // The mouse. In a fight the browser holds it, so that turning never ends at an edge.
    // Where a browser refuses that, the edges of the picture turn too.
    let byMouse = false, held = 0, edge = 0, wasFight = false;
    const locked = () => document.pointerLockElement === canvas;
    const hold = () => {
        if (locked() || !canvas.requestPointerLock) return;
        try { Promise.resolve(canvas.requestPointerLock()).catch(() => {}); } catch (_) {}
    };
    const mouse = event => {
        if (engine._hellyard_screen() !== FIGHT) return;
        byMouse = true;
        // While the browser holds the mouse, only a press or a release counts: some browsers send moves without the button that is down.
        if (event.type !== "pointermove" || event.button >= 0 || !locked()) held = event.buttons;
        const [x] = place(event);
        edge = locked() ? 0 : x < WIDTH * .08 ? -1 : x > WIDTH * .92 ? 1 : 0;
        engine._hellyard_mouse(event.movementX || 0, event.movementY || 0, 0, held & 1, held >> 1 & 1);
    };
    document.addEventListener("pointerlockchange", () => {
        // The browser takes Escape for itself: letting go of the mouse is a pause.
        if (!locked() && engine._hellyard_screen() === FIGHT) tapKey(41);
    });
    const tapKey = code => { engine._hellyard_key(code, 1); engine._hellyard_key(code, 0); };
    const readMouse = () => {
        const fights = engine._hellyard_screen() === FIGHT;
        if (fights && !wasFight && byMouse) hold();
        if (!fights && wasFight && locked()) document.exitPointerLock();
        wasFight = fights;
        canvas.classList.toggle("aims", fights && byMouse);
        document.body.classList.toggle("fights", fights);
        if (fights && edge) engine._hellyard_mouse(edge * 14, 0, 0, held & 1, held >> 1 & 1);
    };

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
        engine._hellyard_finger(finger, ...place(event), 0);
    };
    canvas.addEventListener("pointerdown", event => {
        event.preventDefault();
        canvas.focus({ preventScroll: true });
        wakeSound();
        if (event.pointerType === "mouse") {
            byMouse = true;
            if (engine._hellyard_screen() === FIGHT) {
                hold();
                return mouse(event);
            }
        }
        if (event.button > 0) return;
        try { canvas.setPointerCapture(event.pointerId); } catch (_) {}
        const finger = nextFinger++;
        fingers.set(event.pointerId, finger);
        engine._hellyard_finger(finger, ...place(event), 1);
    });
    canvas.addEventListener("pointermove", event => {
        const finger = fingers.get(event.pointerId);
        if (finger) engine._hellyard_finger(finger, ...place(event), 1);
        else if (event.pointerType === "mouse") mouse(event);
    });
    canvas.addEventListener("pointerup", event => { if (event.pointerType === "mouse") mouse(event); });
    canvas.addEventListener("wheel", event => {
        event.preventDefault();
        if (engine._hellyard_screen() === FIGHT) engine._hellyard_mouse(0, 0, Math.sign(event.deltaY), held & 1, held >> 1 & 1);
    }, { passive: false });
    for (const name of ["pointerup", "lostpointercapture"]) canvas.addEventListener(name, lift);
    // Safari only unlocks sound at the end of a touch.
    canvas.addEventListener("pointerup", wakeSound);
    canvas.addEventListener("contextmenu", event => event.preventDefault());

    // Keys as on a USB keyboard. Only the keys of the game are taken from the page.
    const KEYS = { ArrowRight: 79, ArrowLeft: 80, ArrowDown: 81, ArrowUp: 82, Space: 44, Enter: 40, Escape: 41,
        Digit1: 30, Digit2: 31, Digit3: 32, Digit4: 33,
        KeyA: 4, KeyD: 7, KeyE: 8, KeyF: 9, KeyG: 10, KeyQ: 20, KeyR: 21, KeyM: 16, KeyP: 19, KeyS: 22, KeyW: 26, Tab: 43 };
    const key = down => event => {
        // A Mac tells nothing about keys that come up while Command is down.
        if (event.key === "Meta") for (const code of Object.values(KEYS)) engine._hellyard_key(code, 0);
        if (!panel.hidden) { // Typing a code. A key from before still comes up.
            if (!down && KEYS[event.code]) engine._hellyard_key(KEYS[event.code], 0);
            return;
        }
        // Tab is close to Q and W: in a fight it may not leave the game.
        if (event.code === "Tab" && engine._hellyard_screen() !== FIGHT) return;
        const code = KEYS[event.code];
        if (!code || event.ctrlKey || event.metaKey || event.altKey) {
            if (code && !down) engine._hellyard_key(code, 0);
            return;
        }
        event.preventDefault();
        if (down) wakeSound(), byMouse = byMouse || matchMedia("(pointer: fine)").matches;
        if (!event.repeat) engine._hellyard_key(code, down);
    };
    window.addEventListener("keydown", key(1));
    window.addEventListener("keyup", key(0));

    // The invitation: a page over the game.
    const at = id => document.getElementById(id), panel = at("invite");
    const WHY = { code: "This code is not complete. Copy all of it, from HY1 to END.", other: "That is your own kind of code. You need the one that your friend sends.",
        version: "Your friend has another version of the game." };
    const tell = text => { at("link-note").textContent = text; };
    const show = step => { for (const one of ["step-start", "step-id", "step-codes", "step-send", "step-paste"]) at(one).hidden = one !== step; tell(""); };
    let meeting = null;
    const drop = () => { const old = link; link = null; if (old) old.close(); };
    const unlink = () => { if (meeting) meeting.stop(), meeting = null; drop(); };
    const make = (number, far = document.querySelector("input[name=where]:checked").value === "far") => {
        drop();
        const mine = new HellyardLink(far, {
            open: () => {
                if (link !== mine) return;
                if (meeting) meeting.stop(), meeting = null; // An ID works once.
                engine._hellyard_linked(number);
            },
            close: () => { if (link === mine) link = null, engine._hellyard_linked(-1); },
            packet: bytes => {
                if (link !== mine) return;
                engine.HEAPU8.set(bytes, engine._hellyard_packet_buffer());
                engine._hellyard_packet(bytes.length);
            }
        });
        return link = mine;
    };
    const attempt = async (button, work) => {
        at(button).disabled = true;
        try { await work(); }
        catch (error) {
            console.warn("No link:", error.message);
            tell(WHY[error.message] || "That did not work. Go back and try again.");
        }
        at(button).disabled = false;
    };
    const sendCode = (code, title, text, reply) => {
        show("step-send");
        at("send-title").textContent = title, at("send-text").textContent = text;
        at("mine").value = code, at("theirs").value = "";
        at("reply").hidden = !reply, at("share").hidden = !navigator.share;
    };
    // With a short ID. The one who has it is number 0.
    const OVER = { service: "PeerJS can not be reached now. Use the long codes, or try again.", nobody: "Nobody answers with that ID. Check it, or ask for a new one.", late: "This ID is over. Ask for a new one." };
    const slowly = mine => setTimeout(() => {
        if (link === mine && !panel.hidden) tell("Still no connection. Some networks do not allow a direct one. Try wifi on both sides.");
    }, 20000);
    const meet = () => {
        unlink();
        const mine = new HellyardMeeting({
            id: text => { if (meeting === mine) at("id-mine").textContent = text, tell("Waiting for your friend..."); },
            offer: async () => { const one = make(1, true); await one.invite(); return one.description(); },
            answer: async sdp => {
                const one = make(0, true);
                await one.accept(HellyardLink.code("o", sdp));
                tell("Your friend is here. Connecting...");
                slowly(one);
                return one.description();
            },
            finish: async sdp => { tell("Connecting..."); slowly(link); await link.finish(HellyardLink.code("a", sdp)); },
            waiting: () => tell("Nobody with that ID yet. Still trying..."),
            over: why => { if (meeting !== mine) return; meeting = null, drop(), show("step-start"), at("id-join").disabled = false, tell(OVER[why]); }
        });
        return meeting = mine;
    };
    at("id-make").onclick = () => { show("step-id"); at("id-mine").textContent = ""; tell("Getting an ID..."); meet().host(); };
    at("id-form").onsubmit = event => {
        event.preventDefault();
        const id = HellyardMeeting.clean(at("id-given").value);
        if (!HellyardMeeting.good(id)) return tell("An ID has four letters and numbers, like K7PX.");
        at("id-given").value = id;
        at("id-given").blur();
        tell("Looking for your friend...");
        meet().join(id);
    };
    at("codes").onclick = () => show("step-codes");
    at("make").onclick = () => attempt("make", async () => {
        tell("Making a code...");
        sendCode(await make(0).invite(), "Send this code", "Send it to your friend, with WhatsApp or mail. Keep this page open.", true);
    });
    at("have").onclick = () => { show("step-paste"); at("given").value = ""; at("given").focus(); };
    at("accept").onclick = () => attempt("accept", async () => {
        sendCode(await make(1).accept(at("given").value), "Send this code back", "Send it back to your friend and keep this page open. The fight begins when your friend has pasted it.", false);
        tell("Waiting for your friend...");
    });
    at("connect").onclick = () => attempt("connect", async () => {
        await link.finish(at("theirs").value);
        tell("Connecting...");
        const tried = link;
        setTimeout(() => {
            if (link === tried && !panel.hidden) tell("Still no connection. Some networks do not allow a direct one, often mobile internet. Try wifi on both sides.");
        }, 20000);
    });
    at("copy").onclick = async () => {
        try { await navigator.clipboard.writeText(at("mine").value); }
        catch (_) { at("mine").select(); document.execCommand("copy"); }
        tell("Copied.");
    };
    at("share").onclick = () => navigator.share({ text: at("mine").value }).catch(() => {});
    at("link-back").onclick = () => {
        if (at("step-start").hidden) unlink(), show("step-start");
        else unlink(), tapKey(41);
    };
    // The tap that opened this page over the game may not press what lies under it.
    let opened = 0;
    panel.addEventListener("click", event => {
        if (performance.now() - opened > 500) return;
        event.preventDefault();
        event.stopPropagation();
    }, true);
    panel.addEventListener("keydown", event => {
        if (event.key === "Enter" && event.repeat) event.preventDefault();
        if (event.key !== "Escape") return;
        event.preventDefault();
        at("link-back").click();
    });
    if (!HellyardLink.possible()) for (const one of ["id-make", "id-join", "make", "have"]) at(one).disabled = true;
    const invitation = () => {
        const wanted = !!engine._hellyard_wants_link();
        if (!wanted && (link || meeting)) unlink();
        const open = wanted && !engine._hellyard_together();
        if (open === !panel.hidden) return;
        panel.hidden = !open;
        if (open) opened = performance.now(), show("step-start"), at("id-make").focus();
        else canvas.focus({ preventScroll: true });
        if (open && !HellyardLink.possible()) tell("This browser can not make a direct connection.");
    };

    // Away from the page: let everything go. The game then pauses by itself.
    const leave = () => {
        fingers.clear();
        held = edge = 0;
        engine._hellyard_let_go();
        if (audio && document.hidden) audio.suspend().catch(() => {});
    };
    window.addEventListener("blur", leave);
    canvas.addEventListener("pointercancel", leave);
    document.addEventListener("visibilitychange", () => {
        beat.run(document.hidden && engine._hellyard_together());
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
        const trigger = button => pad && document.hasFocus() ? Math.round((pad.buttons[button]?.value || 0) * 65535) : 0;
        engine._hellyard_triggers(trigger(6), trigger(7));
        engine._hellyard_pad(pad ? 1 : 0, buttons, stick(0), -stick(1), stick(2), -stick(3));
    };

    // A phone that is turned gets a picture of the other shape, but never in the middle of a fight.
    let turned = false;
    matchMedia("(orientation: portrait)").addEventListener("change", () => { turned = !turned; });
    const turnAround = () => {
        const screen = engine._hellyard_screen();
        if (turned && (screen === 0 || screen === 7) && !fingers.size) location.reload();
    };

    const start = performance.now();
    let stopped = false;
    const step = time => {
        if (stopped) return;
        try {
            if (done < 100) done = engine._hellyard_prepare(12);
            readField();
            readPad();
            readMouse();
            engine._hellyard_step(Math.max(0, time - start));
            invitation();
            if (document.hidden) return;
            controls.update();
            turnAround();
            paint();
        } catch (error) {
            stopped = true;
            console.error(error);
            say("The game stopped. Load the page again.");
        }
    };
    const frame = time => {
        if (stopped) return;
        requestAnimationFrame(frame);
        step(time);
    };
    // A fight between two people goes on when this page is not looked at. A hidden page
    // gets no pictures and slow clocks, but a worker keeps ticking.
    const beat = (() => {
        let worker = null, timer = 0;
        const tick = () => step(performance.now());
        return { run(on) {
            if (worker) worker.terminate(), worker = null;
            clearInterval(timer);
            if (!on) return;
            try {
                worker = new Worker(URL.createObjectURL(new Blob(["setInterval(() => postMessage(0), 33)"], { type: "text/javascript" })));
                worker.onmessage = tick;
            } catch (_) { timer = setInterval(tick, 33); }
        } };
    })();
    say("");
    canvas.focus({ preventScroll: true });
    requestAnimationFrame(frame);

    // For the browser test.
    window.hellyard = { engine, yardGiven, get fieldGiven() { return fieldGiven; }, get audio() { return audio; }, get speaker() { return speaker; }, get link() { return link; } };
})();
