//
//  FORTRESS — offline signed, pinned A/B release; no arbitrary downloads.
//
import {CORE,NEITH} from '../permanent-contact/supervisor.mjs';
import {check,exact,isHex,hash,digest,sign,verify,verifier} from './crypto.mjs';

export const MAX_FIRMWARE=1024*1024;
function manifestShape(m) {
    check(exact(m,['version','core','neith','slots'])&&m.version===1&&m.core===CORE&&m.neith===NEITH&&
        exact(m.slots,['A','B']),'Release pin mismatch');
    for(const [name,revision] of [['A',1],['B',2]]) {
        const s=m.slots[name];
        check(exact(s,['revision','sha256','bytes'])&&s.revision===revision&&isHex(s.sha256,32)&&
            Number.isSafeInteger(s.bytes)&&s.bytes>=8&&s.bytes<=MAX_FIRMWARE,'Invalid release slot');
    }
    check(m.slots.A.sha256!==m.slots.B.sha256,'Slots must be distinct');
}

export async function signRelease(binaries,key) {
    const slots={};
    for(const [name,revision] of [['A',1],['B',2]]) {
        const b=binaries[name];
        check(b instanceof Uint8Array&&b.length>=8&&b.length<=MAX_FIRMWARE&&WebAssembly.validate(b),'Invalid WASM binary');
        slots[name]={revision,sha256:await hash(b),bytes:b.length};
    }
    const manifest={version:1,core:CORE,neith:NEITH,slots};
    manifestShape(manifest);
    return {manifest,signature:await sign(key,'release',manifest)};
}

// The separately pinned release digest rejects a correctly signed old manifest.
// With bytes supplied, validate their exact hashes before compilation/packaging.
export async function verifyRelease(signed,releasePublic,expected,binaries=null) {
    check(exact(signed,['manifest','signature'])&&isHex(expected,32),'Missing release pin');
    manifestShape(signed.manifest);
    const release=await digest(signed.manifest);
    check(release===expected,'Unapproved release digest');
    await verify(await verifier(releasePublic),'release',signed.manifest,signed.signature);
    if(binaries)for(const name of ['A','B']) {
        const data=binaries[name],s=signed.manifest.slots[name];
        check(data instanceof Uint8Array&&data.length===s.bytes&&await hash(data)===s.sha256&&WebAssembly.validate(data),
            'Firmware hash or size mismatch');
    }
    return {release,slots:Object.freeze({A:Object.freeze({...signed.manifest.slots.A}),B:Object.freeze({...signed.manifest.slots.B})})};
}
