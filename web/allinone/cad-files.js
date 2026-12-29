// KiCad project ZIP support from the existing Labs RIZZISTA browser host.
(function(root){
    "use strict";
    const MAX_FILE = 8 * 1024 * 1024;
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
    const tooLarge = name => name + " is larger than 8 MB and was left out.";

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

    root.AllInOneCadFiles=Object.freeze({unzip,zip,KICAD,MAX_FILE,MAX_ZIP});
})(globalThis);
