// =============================================================================
// PERMANENT CONTACT — two real WASM slots, unchanged RC1
// A is the original ROD binary. B adds one Labs-only executable export.
// =============================================================================
import {createHash} from 'node:crypto';
import {readFileSync, writeFileSync, mkdirSync} from 'node:fs';
import {pathToFileURL} from 'node:url';
import {resolve} from 'node:path';

export const ORIGINAL = '8e10688e8394f2d7069e253c9eda7b79291db941b72ab28887020cf0b6710f48';
export const sha = b => createHash('sha256').update(b).digest('hex');
const uleb = n => {const a=[]; do {a.push((n&127)|(n>127?128:0));n>>>=7;}while(n);return Buffer.from(a);};
function readUleb(b, at) {
    let n=0, shift=0;
    for(let i=at;i<b.length&&shift<35;i++,shift+=7) {
        n+=(b[i]&127)*2**shift;
        if(!(b[i]&128)) return [n,i+1];
    }
    throw Error('Invalid WASM LEB');
}
const concat = (...parts) => Buffer.concat(parts);
const section = (id, body) => concat(Buffer.from([id]),uleb(body.length),body);
function appendVector(body, item) {
    const [n,at]=readUleb(body,0);
    return concat(uleb(n+1),body.subarray(at),item);
}

export function upgrade(source) {
    const b=Buffer.from(source), w=new WebAssembly.Module(b);
    const imports=WebAssembly.Module.imports(w);
    if(imports.length!==5||imports.some(i=>i.kind!=='function'||i.module!=='rod_host')||
       WebAssembly.Module.exports(w).some(e=>e.name==='pc_revision')) throw Error('Unexpected base runtime');
    const parts=[], sections=new Map();
    for(let at=8;at<b.length;) {
        const id=b[at++], [len,start]=readUleb(b,at), end=start+len;
        if(end>b.length) throw Error('Invalid WASM section');
        const body=b.subarray(start,end);parts.push({id,body});
        if(id) sections.set(id,body);
        at=end;
    }
    const [types]=readUleb(sections.get(1),0), [functions]=readUleb(sections.get(3),0);
    const [codes]=readUleb(sections.get(10),0);
    if(functions!==codes) throw Error('Function/code count mismatch');
    const name=Buffer.from('pc_revision');
    // wasm32 function () -> i32 { return 2; }; no memory or Core changes.
    const extra=Buffer.from([0x00,0x41,0x02,0x0b]);
    const replacements=new Map([
        [1,appendVector(sections.get(1),Buffer.from([0x60,0,1,0x7f]))],
        [3,appendVector(sections.get(3),uleb(types))],
        [7,appendVector(sections.get(7),concat(uleb(name.length),name,Buffer.from([0]),uleb(imports.length+functions)))],
        [10,appendVector(sections.get(10),concat(uleb(extra.length),extra))]
    ]);
    const result=concat(b.subarray(0,8),...parts.map(({id,body})=>section(id,replacements.get(id)??body)));
    if(!WebAssembly.validate(result)) throw Error('Invalid candidate WASM');
    return result;
}

export function prepare(input, output, pinned=false) {
    const a=readFileSync(input);
    if(pinned&&sha(a)!==ORIGINAL) throw Error('Original immutable binary hash mismatch');
    const b=upgrade(a);
    mkdirSync(output,{recursive:true});
    writeFileSync(resolve(output,'A.wasm'),a);
    writeFileSync(resolve(output,'B.wasm'),b);
    const manifest={A:{revision:1,sha256:sha(a),bytes:a.length},B:{revision:2,sha256:sha(b),bytes:b.length}};
    writeFileSync(resolve(output,'manifest.mjs'),'export default '+JSON.stringify(manifest,null,2)+';\n');
    return manifest;
}

if(process.argv[1]&&pathToFileURL(resolve(process.argv[1])).href===import.meta.url) {
    const [, ,input,output,flag]=process.argv;
    if(!input||!output) throw Error('Usage: node releases.mjs INPUT OUTPUT [--pinned]');
    console.log(JSON.stringify(prepare(input,output,flag==='--pinned')));
}
