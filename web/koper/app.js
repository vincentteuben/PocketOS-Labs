// PocketOS Labs - Koper - browser window, finger and files.
// Nothing is sent anywhere: chosen files go to the memory of this page only.
"use strict";

(async () => {
    const VERSION = "Koper 0.1.0";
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
    const [width, height] = screenSize();
    try {
        koper = await createKoper();
        if (!koper._koper_start(width, height)) throw Error("PocketOS did not start.");
    } catch (error) {
        status("This browser cannot start Koper: " + (error.message || error));
        return;
    }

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
    addEventListener("resize", fit);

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
        canvas.focus({preventScroll: true});
        canvas.setPointerCapture(event.pointerId);
        const p = place(event);
        fingers.set(event.pointerId, p);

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

    canvas.addEventListener("keydown", event => {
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


    async function take(list) {
        const files = [...list];
        if (!files.length) return;
        status("");
        try {
            const read = [];
            for (const file of files) {
                if (files.length > 1 && !file.name.toLowerCase().endsWith(".kicad_sch")) continue;
                if (file.size > MAX_FILE) throw Error(file.name + " is larger than 16 MB.");
                read.push([file.name, new Uint8Array(await file.arrayBuffer())]);
            }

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


    let shown = 0;
    function show() {
        const start = koper._koper_pixels() >>> 1;
        const pixels = koper.HEAPU16.subarray(start, start + width * height);
        const out = raster.data;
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
            status("Koper stopped. Reload the page to start again.");
            console.error(error);
            return;
        }

        // The app asked for a file during this tap, so the browser allows it.
        if (koper._koper_take_file_request()) picker.click();

        const count = koper._koper_frames();
        if (count !== shown) {
            shown = count;
            show();
            const words = "PocketOS screen. Koper: " + koper.UTF8ToString(koper._koper_situation());
            if (canvas.getAttribute("aria-label") !== words) canvas.setAttribute("aria-label", words);
        }
        requestAnimationFrame(frame);
    }
    requestAnimationFrame(frame);
})();
