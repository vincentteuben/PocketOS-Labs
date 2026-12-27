// PocketOS Labs - RIZZISTA - browser window, finger and files.
// Nothing is sent anywhere: chosen files go to the memory of this page, and
// Save gives the changed files back as a download.
"use strict";

(async () => {
    const studio = document.body.dataset.studio === "1" && new URLSearchParams(location.search).get("classic") !== "1";
    // Studio renderer: Render II (smooth materials and fitted perspective).
    const VERSION = studio ? "RIZZISTA Studio • Labs" : "RIZZISTA 1.0 RC1";
    const MAX_FILE = 16 * 1024 * 1024;
    const $ = id => document.getElementById(id);
    const canvas = $("screen"), picker = $("files");
    $("version").textContent = VERSION;

    function status(message) {
        $("status").textContent = message;
        $("status").hidden = !message;
    }

    // The PocketOS screen gets the shape of the window, once at the start.
    function screenSize() {
        const room = document.querySelector("main").getBoundingClientRect();
        const ratio = Math.min(2.2, Math.max(1 / 2.2, room.width / room.height));
        const short = 720, even = value => Math.round(value / 2) * 2;
        return ratio >= 1 ? [even(short * ratio), short] : [short, even(short / ratio)];
    }

    let koper;
    $("studio-controls").hidden = !studio;
    document.body.classList.toggle("studio", studio);
    const [width, height] = screenSize();
    try {
        koper = await createKoper();
        koper._koper_studio(studio ? 1 : 0);
        if (!koper._koper_start(width, height)) throw Error("PocketOS did not start.");
    } catch (error) {
        status("This browser cannot start RIZZISTA: " + (error.message || error));
        return;
    }

    $("theme").onclick = () => koper._koper_studio_action(1);
    $("model").onclick = () => koper._koper_studio_action(2);
    $("board").onclick = () => koper._koper_studio_action(3);
    $("fullscreen").onclick = async () => {
        if (document.fullscreenElement) await document.exitFullscreen();
        else if (document.documentElement.requestFullscreen) {
            try { await document.documentElement.requestFullscreen(); }
            catch { status("Fullscreen is unavailable in this browser."); }
        } else status("For fullscreen on iPad, add RIZZISTA to your Home Screen.");
    };
    canvas.width = width;
    canvas.height = height;
    const context = canvas.getContext("2d", {alpha: false});
    const raster = context.createImageData(width, height);

    function fit() {
        const room = document.querySelector("main").getBoundingClientRect();
        const scale = Math.min(room.width / width, room.height / height);
        canvas.style.width = Math.floor(width * scale) + "px";
        canvas.style.height = Math.floor(height * scale) + "px";
    }
    fit();
    addEventListener("resize", () => {
        fit();
        const room = document.querySelector("main").getBoundingClientRect();
        if (Math.max(room.width / room.height, room.height / room.width) > 1.2 && (room.width > room.height) !== (width > height))
            status("RIZZISTA keeps the shape it started with. Turn back, or save and reload the page.");
        else if ($("status").textContent.startsWith("RIZZISTA keeps")) status("");
    });

    function place(event) {
        const box = canvas.getBoundingClientRect();
        return {x: (event.clientX - box.left) * width / box.width, y: (event.clientY - box.top) * height / box.height};
    }


    // One finger is the PocketOS finger. Two fingers zoom.
    const fingers = new Map();
    let pinching = false;

    function spread() {
        const [a, b] = [...fingers.values()];
        return {distance: Math.max(1, Math.hypot(a.x - b.x, a.y - b.y)), x: (a.x + b.x) / 2, y: (a.y + b.y) / 2};
    }

    canvas.addEventListener("pointerdown", event => {
        if (event.button) return;
        event.preventDefault();
        status(""); // The message was seen.
        canvas.focus({preventScroll: true});
        canvas.setPointerCapture(event.pointerId);
        const p = place(event);
        fingers.set(event.pointerId, p);

        // A mouse comes with a real keyboard, a finger needs the one on the screen.
        if (!koper._koper_editing()) koper._koper_has_keyboard(event.pointerType === "mouse" ? 1 : 0);

        if (fingers.size === 1 && !pinching) koper._koper_touch(p.x, p.y, 1);
        else if (fingers.size === 2 && !pinching) {
            // Let go outside every button, so a pinch never presses one.
            pinching = true;
            koper._koper_cancel();
        }
    });
    canvas.addEventListener("pointermove", event => {
        if (!fingers.has(event.pointerId)) return;
        const before = fingers.size === 2 ? spread() : null;
        const p = place(event);
        fingers.set(event.pointerId, p);

        if (before) {
            const after = spread();
            koper._koper_pinch(after.distance / before.distance, after.x, after.y);
            koper._koper_pan(after.x - before.x, after.y - before.y);
        } else if (!pinching) koper._koper_touch(p.x, p.y, 1);
    });
    function lift(event, cancelled) {
        const p = fingers.get(event.pointerId);
        if (!p) return;
        fingers.delete(event.pointerId);
        if (!pinching && cancelled) koper._koper_cancel();
        else if (!pinching) koper._koper_touch(p.x, p.y, 0);
        if (!fingers.size) pinching = false;
    }
    canvas.addEventListener("pointerup", event => lift(event, false));
    canvas.addEventListener("pointercancel", event => lift(event, true));

    canvas.addEventListener("wheel", event => {
        event.preventDefault();
        const p = place(event);
        const lines = event.deltaMode === 1 ? 30 : 1;
        koper._koper_pinch(Math.exp(-Math.max(-200, Math.min(200, event.deltaY * lines)) * 0.0025), p.x, p.y);
    }, {passive: false});

    const type = text => { for (const sign of text) if (sign >= " " && sign <= "~") koper._koper_key(sign.charCodeAt(0)); };
    canvas.addEventListener("paste", event => {
        if (!koper._koper_editing()) return;
        event.preventDefault();
        type(event.clipboardData.getData("text"));
    });

    canvas.addEventListener("keydown", event => {
        if (koper._koper_editing()) {
            // The numbers of PocketOSTextKey.
            const key = {Backspace: 256, Enter: 257, Escape: 258, ArrowLeft: 259, ArrowRight: 260}[event.key];
            // Right Alt counts as Ctrl and Alt together on many keyboards.
            const command = event.metaKey || (event.ctrlKey && !event.altKey);
            if (command || (!key && event.key.length !== 1)) return;
            event.preventDefault();
            if (key) koper._koper_key(key);
            else type(event.key);
            return;
        }

        const step = 80, middle = [width / 2, height / 2];
        const action = {
            ArrowLeft: () => koper._koper_pan(step, 0), ArrowRight: () => koper._koper_pan(-step, 0),
            ArrowUp: () => koper._koper_pan(0, step), ArrowDown: () => koper._koper_pan(0, -step),
            "+": () => koper._koper_pinch(1.3, ...middle), "=": () => koper._koper_pinch(1.3, ...middle),
            "-": () => koper._koper_pinch(1 / 1.3, ...middle)
        }[event.key];
        if (!action || event.ctrlKey || event.metaKey) return;
        event.preventDefault();
        action();
    });


    // The KiCad files in a zip, such as the one that Save makes. Claude's page
    // and some phones save nothing else, so it has to open again as it is.
    async function unzip(file) {
        const bytes = new Uint8Array(await file.arrayBuffer());
        const view = new DataView(bytes.buffer);
        const damaged = () => Error(file.name + " is damaged or not a zip.");

        // The list stands at the end, before a remark of at most 65,535 letters.
        let end = bytes.length - 22;
        while (end >= 0 && end > bytes.length - 65558 && view.getUint32(end, true) !== 0x06054b50) --end;
        if (end < 0 || view.getUint32(end, true) !== 0x06054b50) throw damaged();
        if (view.getUint32(end + 16, true) === 0xffffffff || view.getUint16(end + 10, true) === 0xffff)
            throw Error(file.name + " is packed in another way, unpack it first.");

        const files = [], names = new Set();
        let skipped = "", total = 0;
        try {
            let at = view.getUint32(end + 16, true);
            for (let left = view.getUint16(end + 10, true); left; --left) {
                if (view.getUint32(at, true) !== 0x02014b50) throw damaged();
                const flags = view.getUint16(at + 8, true), method = view.getUint16(at + 10, true);
                const sum = view.getUint32(at + 16, true), packed = view.getUint32(at + 20, true), size = view.getUint32(at + 24, true);
                const nameSize = view.getUint16(at + 28, true), start = view.getUint32(at + 42, true);
                const path = new TextDecoder().decode(bytes.subarray(at + 46, at + 46 + nameSize));
                at += 46 + nameSize + view.getUint16(at + 30, true) + view.getUint16(at + 32, true);

                // A Mac adds files that begin with "._" and hold no drawing.
                const name = path.split(/[\/\\]/).pop();
                if (!KICAD.test(name) || name.startsWith("._")) continue;
                if (flags & 1) throw Error(file.name + " has a password, unpack it first.");
                if (method !== 0 && method !== 8) throw Error(file.name + " is packed in another way, unpack it first.");
                if (packed === 0xffffffff || size === 0xffffffff || start === 0xffffffff)
                    throw Error(file.name + " is packed in another way, unpack it first.");
                if (size > MAX_FILE) {
                    skipped = skipped || tooLarge(name);
                    continue;
                }
                if ((total += size) > MAX_ZIP || names.size === 2000) throw Error(file.name + " holds too much, unpack it first.");
                if (view.getUint32(start, true) !== 0x04034b50) throw damaged();
                const data = start + 30 + view.getUint16(start + 26, true) + view.getUint16(start + 28, true);
                if (data + packed > bytes.length) throw damaged();
                if (names.has(name)) throw Error(file.name + " has two files called " + name + ", unpack it and choose one.");
                const packedBytes = bytes.subarray(data, data + packed);
                const content = method ? await unpack(packedBytes, size) : packedBytes;
                if (content.length !== size || crc32(content) !== sum) throw damaged();
                names.add(name);
                files.push([name, content]);
            }
        } catch (error) {
            throw error instanceof RangeError || error instanceof TypeError ? damaged() : error;
        }
        if (!files.length) throw Error(skipped || file.name + " has no KiCad schematic or board in it.");
        return {files, skipped};
    }

    // At most (size) bytes come out, whatever the zip says.
    async function unpack(bytes, size) {
        if (!globalThis.DecompressionStream) throw Error("This browser cannot open a zip, unpack it first.");
        const reader = new Blob([bytes]).stream().pipeThrough(new DecompressionStream("deflate-raw")).getReader();
        const out = new Uint8Array(size);
        for (let done = 0;;) {
            const part = await reader.read();
            if (part.done) return out.subarray(0, done);
            if (done + part.value.length > size) throw new RangeError();
            out.set(part.value, done);
            done += part.value.length;
        }
    }

    const KICAD = /\.kicad_(sch|pcb|pro)$/i;
    const MAX_ZIP = 64 * 1024 * 1024;
    const tooLarge = name => name + " is larger than 16 MB and was left out.";

    function unsaved() {
        if (!koper._koper_unsaved()) return false;
        status("There are changes that are not saved. Press Save or Undo first.");
        return true;
    }

    async function take(list) {
        const files = [...list];
        if (!files.length || unsaved()) return;
        status("");
        try {
            const read = [];
            let skipped = "";
            for (const file of files) {
                if (/\.zip$/i.test(file.name)) {
                    if (file.size > MAX_ZIP) throw Error(file.name + " is larger than 64 MB, unpack it first.");
                    const inside = await unzip(file);
                    read.push(...inside.files);
                    skipped = skipped || inside.skipped;
                    continue;
                }
                if (files.length > 1 && !KICAD.test(file.name)) continue;
                if (file.size > MAX_FILE) {
                    // One board that is too large must not stop the rest of its project.
                    if (files.length === 1) throw Error(file.name + " is larger than 16 MB.");
                    skipped = skipped || tooLarge(file.name);
                    continue;
                }
                read.push([file.name, new Uint8Array(await file.arrayBuffer())]);
            }

            // Reading takes a moment, and something can have changed meanwhile.
            if (unsaved()) return;
            koper._koper_clear_files();
            for (const [name, bytes] of read) {
                const nameSize = koper.lengthBytesUTF8(name) + 1;
                const memory = koper._malloc(nameSize + bytes.length + 1);
                if (!memory) throw Error("Not enough memory for " + name);
                koper.stringToUTF8(name, memory, nameSize);
                koper.HEAPU8.set(bytes, memory + nameSize);
                koper._koper_add_file(memory, memory + nameSize, bytes.length);
                koper._free(memory);
            }
            koper._koper_publish_files();
            if (skipped) status(skipped);
        } catch (error) {
            status("Cannot read the file: " + (error.message || error));
        }
    }

    picker.addEventListener("change", async () => {
        await take(picker.files);
        picker.value = "";
    });
    addEventListener("dragover", event => { event.preventDefault(); document.body.classList.add("drop"); });
    addEventListener("dragleave", event => { if (!event.relatedTarget) document.body.classList.remove("drop"); });
    addEventListener("drop", event => {
        event.preventDefault();
        document.body.classList.remove("drop");
        take(event.dataTransfer.files);
    });


    // Claude lets a page offer a few kinds of files, and a schematic is not one
    // of them. There the changed files go in a zip.
    const inClaude = Boolean(globalThis.claude && globalThis.claude.use);
    const claudeDownloads = inClaude ? globalThis.claude.use("downloads").catch(() => null) : null;

    function crc32(bytes) {
        let crc = ~0;
        for (const byte of bytes) {
            crc ^= byte;
            for (let bit = 0; bit < 8; ++bit) crc = crc >>> 1 ^ (crc & 1 ? 0xedb88320 : 0);
        }
        return ~crc >>> 0;
    }

    // A zip without compression: for each file a header and its bytes, then a list.
    function zip(files) {
        const now = new Date();
        const time = now.getHours() << 11 | now.getMinutes() << 5 | now.getSeconds() >> 1;
        const day = now.getFullYear() - 1980 << 9 | now.getMonth() + 1 << 5 | now.getDate();
        const numbers = list => {
            const view = new DataView(new ArrayBuffer(list.reduce((sum, [size]) => sum + size, 0)));
            let at = 0;
            for (const [size, value] of list) {
                if (size === 2) view.setUint16(at, value, true);
                else view.setUint32(at, value, true);
                at += size;
            }
            return new Uint8Array(view.buffer);
        };

        const body = [], index = [];
        let offset = 0, indexSize = 0;
        for (const file of files) {
            const name = new TextEncoder().encode(file.name), size = file.bytes.length;
            // Version 2.0, names in UTF-8, stored as they are.
            const common = [[2, 20], [2, 0x800], [2, 0], [2, time], [2, day], [4, crc32(file.bytes)], [4, size], [4, size],
                [2, name.length], [2, 0]];
            const local = numbers([[4, 0x04034b50], ...common]);
            const entry = numbers([[4, 0x02014b50], [2, 20], ...common, [2, 0], [2, 0], [2, 0], [4, 0], [4, offset]]);
            body.push(local, name, file.bytes);
            index.push(entry, name);
            offset += local.length + name.length + size;
            indexSize += entry.length + name.length;
        }
        const end = numbers([[4, 0x06054b50], [2, 0], [2, 0], [2, files.length], [2, files.length], [4, indexSize],
            [4, offset], [2, 0]]);
        return new Blob([...body, ...index, end], {type: "application/zip"});
    }

    // Returns where the files went. Throws with a readable reason.
    async function store(files) {
        const single = files.length === 1 && !inClaude;
        const name = single ? files[0].name : files[0].name.replace(/\.kicad_(sch|pcb)$/i, "") + ".zip";
        const blob = single ? new Blob([files[0].bytes]) : zip(files);

        if (inClaude) {
            const downloads = await claudeDownloads;
            if (!downloads) throw Error("Saving does not work in this window");
            try {
                await downloads.save({filename: name, data: blob});
            } catch (error) {
                throw Error({declined: "You did not allow the download",
                    rate_limited: "Another download is still waiting, try again soon",
                    host_unavailable: "This app cannot save, open the page in a browser"}[error.code]
                    || "The download did not work");
            }
        } else {
            const link = document.createElement("a");
            link.href = URL.createObjectURL(blob);
            link.download = name;
            link.click();
            setTimeout(() => URL.revokeObjectURL(link.href), 60000);
        }
        return "Look for " + name + " in your downloads";
    }

    async function save(count) {
        const files = [];
        for (let i = 0; i < count; ++i) {
            const start = koper._koper_save_data(i);
            files.push({name: koper.UTF8ToString(koper._koper_save_name(i)),
                bytes: koper.HEAPU8.slice(start, start + koper._koper_save_size(i))});
        }

        let saved = false, words;
        try {
            words = await store(files);
            saved = true;
        } catch (error) {
            words = error.message;
        }
        const size = koper.lengthBytesUTF8(words) + 1, memory = koper._malloc(size);
        koper.stringToUTF8(words, memory, size);
        koper._koper_finish_save(saved ? 1 : 0, memory);
        koper._free(memory);
    }

    addEventListener("beforeunload", event => { if (koper._koper_unsaved()) event.preventDefault(); });


    let shown = 0;
    function show() {
        const start = koper._koper_pixels() >>> 1;
        const pixels = koper.HEAPU16.subarray(start, start + width * height);
        const out = raster.data;
        if (studio) {
            const p = pixels[0];
            document.body.classList.toggle("dark", (p >>> 11) + ((p >>> 5) & 63) / 2 + (p & 31) < 40);
        }
        for (let i = 0, k = 0; i < pixels.length; ++i, k += 4) {
            const p = pixels[i];
            out[k] = (p >>> 11) * 255 / 31;
            out[k + 1] = ((p >>> 5) & 63) * 255 / 63;
            out[k + 2] = (p & 31) * 255 / 31;
            out[k + 3] = 255;
        }
        context.putImageData(raster, 0, 0);
    }

    const epoch = performance.now();
    function frame() {
        try {
            koper._koper_step(performance.now() - epoch);
        } catch (error) {
            status("RIZZISTA stopped. Reload the page to start again.");
            console.error(error);
            return;
        }

        // The app asked for a file during this tap, so the browser allows it.
        if (koper._koper_take_file_request()) picker.click();
        const toSave = koper._koper_take_save();
        if (toSave) save(toSave);

        const count = koper._koper_frames();
        if (count !== shown) {
            shown = count;
            show();
            const words = "PocketOS screen. RIZZISTA: " + koper.UTF8ToString(koper._koper_situation());
            if (canvas.getAttribute("aria-label") !== words) canvas.setAttribute("aria-label", words);
            if (studio) {
                const model = words.includes("FENIX 3D"), board = words.includes(", board");
                $("model").disabled = !board || model;
                $("board").disabled = !model;
            }
        }
        requestAnimationFrame(frame);
    }
    requestAnimationFrame(frame);
})();
