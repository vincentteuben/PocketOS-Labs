"use strict";
// RIZZISTA ZIP transport FAST with the repository's actual 555 project.
// This is the file-device boundary; the native FAST verifies its CAD engine.
const assert = require("node:assert/strict");
const fs = require("node:fs"), path = require("node:path");
require("../../web/allinone/cad-files.js");
const { zip, unzip, MAX_FILE } = globalThis.AllInOneCadFiles;
const root = path.resolve(__dirname, "../../examples/koper");
const fixture = ["555-blinker.kicad_sch", "555-blinker.kicad_pcb"].map(name => ({ name, bytes: fs.readFileSync(path.join(root, name)) }));
const file = (blob, name = "project.zip") => ({ name, size: blob.size, arrayBuffer: () => blob.arrayBuffer() });

(async () => {
    const valid = zip(fixture);
    const opened = await unzip(file(valid));
    assert.equal(opened.files.length, 2);
    for (let i = 0; i < fixture.length; ++i) {
        assert.equal(opened.files[i][0], fixture[i].name);
        assert.deepEqual(Buffer.from(opened.files[i][1]), fixture[i].bytes);
    }
    const flattened = await unzip(file(zip([
        { name: "subdir/555.kicad_sch", bytes: fixture[0].bytes },
        { name: "__MACOSX/._555.kicad_sch", bytes: Buffer.from("metadata") },
        { name: "notes.txt", bytes: Buffer.from("ignored") }
    ])));
    assert.deepEqual(flattened.files.map(x => x[0]), ["555.kicad_sch"]);
    assert.deepEqual(Buffer.from(flattened.files[0][1]), fixture[0].bytes);
    await assert.rejects(() => unzip(file(zip([
        { name: "a/same.kicad_pcb", bytes: fixture[1].bytes },
        { name: "b/same.kicad_pcb", bytes: fixture[1].bytes }
    ]))), /two files called/);
    await assert.rejects(() => unzip(file(zip([{ name: "notes.txt", bytes: Buffer.from("text") }]))), /no KiCad/);
    const data = new Uint8Array(await valid.arrayBuffer());
    const corrupted = data.slice();
    // Change a schematic byte without recomputing its CRC.
    corrupted[30 + new TextEncoder().encode(fixture[0].name).length + 3] ^= 0x7f;
    await assert.rejects(() => unzip(file(new Blob([corrupted]))), /damaged/);
    await assert.rejects(() => unzip(file(new Blob([data.slice(0, -22)]))), /damaged/);
    const oversized = data.slice(), view = new DataView(oversized.buffer);
    const directory = view.getUint32(oversized.length - 22 + 16, true);
    view.setUint32(directory + 24, MAX_FILE + 1, true);
    const skipped = await unzip(file(new Blob([oversized])));
    assert.equal(skipped.files.length, 1);
    assert.match(skipped.skipped, /larger than 8 MB/);
    console.log("ALL IN ONE CAD ZIP FAST PASS: actual 555 roundtrip, metadata filtering, basename isolation, duplicates, CRC, truncation and bounded storage.");
})().catch(err => { console.error(err); process.exitCode = 1; });
