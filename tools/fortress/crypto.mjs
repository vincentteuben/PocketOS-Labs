//
//  PocketOS FORTRESS — WebCrypto only, no home-made crypto primitives.
//
import {check,hex,unhex,random,isHex,validId,exact,REQUEST,RESPONSE} from '../radio-admin/protocol.mjs';

const enc=new TextEncoder();
const curve={name:'ECDSA',namedCurve:'P-256'};
const signing={name:'ECDSA',hash:'SHA-256'};
const exchange={name:'ECDH',namedCurve:'P-256'};
const subtle=crypto.subtle;
export const MAX_MESSAGE=8192, FRAME=224, HEADER=12, TAG=16, CHUNK=FRAME-HEADER-TAG;
export const MAX_FRAGMENTS=Math.ceil(MAX_MESSAGE/CHUNK), MAX_COMMANDS=64;

export function canonical(value,depth=0) {
    check(depth<=16,'JSON depth');
    if(value===null||typeof value==='string'||typeof value==='boolean'||Number.isFinite(value))return JSON.stringify(value);
    if(Array.isArray(value))return '['+value.map(v=>canonical(v,depth+1)).join(',')+']';
    check(value&&typeof value==='object','Invalid canonical JSON');
    return '{'+Object.keys(value).sort().map(k=>JSON.stringify(k)+':'+canonical(value[k],depth+1)).join(',')+'}';
}

const cat=(...parts)=>{
    const data=new Uint8Array(parts.reduce((n,x)=>n+x.length,0));
    let offset=0;for(const p of parts){data.set(p,offset);offset+=p.length;}
    return data;
};
const domain=(name,value)=>enc.encode('PocketOS FORTRESS v1 '+name+'\0'+canonical(value));
export const hash=async b=>hex(new Uint8Array(await subtle.digest('SHA-256',b)));
export const digest=value=>hash(enc.encode(canonical(value)));

export async function identityPair() {
    const pair=await subtle.generateKey(curve,true,['sign','verify']);
    return {publicKey:hex(new Uint8Array(await subtle.exportKey('raw',pair.publicKey))),
        privateKey:hex(new Uint8Array(await subtle.exportKey('pkcs8',pair.privateKey)))};
}
export async function verifier(raw) {
    check(isHex(raw,65)&&raw.startsWith('04'),'Invalid P-256 public key');
    return subtle.importKey('raw',unhex(raw),curve,false,['verify']);
}
export async function signer(pkcs8) {
    check(typeof pkcs8==='string'&&pkcs8.length<=512&&pkcs8.length>=64&&pkcs8.length%2===0&&/^[0-9a-f]+$/.test(pkcs8),'Missing or invalid identity secret');
    const data=unhex(pkcs8);
    try{return await subtle.importKey('pkcs8',data,curve,false,['sign']);}
    finally{data.fill(0);}
}
export async function sign(key,name,value) {
    return hex(new Uint8Array(await subtle.sign(signing,key,domain(name,value))));
}
export async function verify(key,name,value,signature) {
    check(isHex(signature,64)&&await subtle.verify(signing,key,unhex(signature),domain(name,value)),'Signature rejected');
}
export async function identity(raw,privateKey) {
    const verifyKey=await verifier(raw),fingerprint=await hash(unhex(raw)),euid=fingerprint.slice(0,16);
    check(validId(euid),'Reserved derived EUID');
    let signKey=null;
    if(privateKey!==undefined) {
        signKey=await signer(privateKey);
        await verify(verifyKey,'key-check',fingerprint,await sign(signKey,'key-check',fingerprint));
    }
    return {fingerprint,euid,verifyKey,signKey};
}

export async function ephemeral() {
    const pair=await subtle.generateKey(exchange,false,['deriveBits']);
    return {privateKey:pair.privateKey,publicKey:hex(new Uint8Array(await subtle.exportKey('raw',pair.publicKey)))};
}

export async function sessionKeys(privateKey,peer,transcript) {
    check(isHex(peer,65)&&peer.startsWith('04')&&isHex(transcript,32),'Invalid handshake key or transcript');
    const publicKey=await subtle.importKey('raw',unhex(peer),exchange,false,[]);
    const secret=new Uint8Array(await subtle.deriveBits({name:'ECDH',public:publicKey},privateKey,256));
    try {
        const base=await subtle.importKey('raw',secret,'HKDF',false,['deriveKey']);
        const key=purpose=>subtle.deriveKey({name:'HKDF',hash:'SHA-256',salt:unhex(transcript),
            info:enc.encode('PocketOS FORTRESS v1 '+purpose)},base,{name:'AES-GCM',length:256},false,['encrypt','decrypt']);
        return {request:await key('request'),response:await key('response')};
    } finally {secret.fill(0);}
}

// Each key is unique to the signed ephemeral handshake and direction.
// A 96-bit IV encodes the sequence and fragment index; no caller controls it.
// Strictly increasing seal counters prevent nonce reuse even after failure.
export function channel({key,transcript,source,destination,direction}) {
    check(isHex(transcript,32)&&validId(source)&&validId(destination)&&source!==destination,'Invalid channel context');
    check(direction===REQUEST||direction===RESPONSE,'Invalid channel direction');
    const binding=cat(enc.encode('PocketOS FORTRESS v1 AEAD\0'),unhex(transcript),unhex(source),unhex(destination));
    let next=1;
    const params=(header,seq,index)=>{
        const iv=new Uint8Array(12),v=new DataView(iv.buffer);
        iv[0]=direction;v.setUint32(4,seq);v.setUint32(8,index);
        return {name:'AES-GCM',iv,additionalData:cat(binding,header),tagLength:128};
    };
    return {
        async seal(sequence,value) {
            check(sequence===next&&next<=MAX_COMMANDS,'Seal sequence rejected');next++;
            const body=enc.encode(JSON.stringify(value));
            check(body.length>0&&body.length<=MAX_MESSAGE,'Message limit');
            const count=Math.ceil(body.length/CHUNK),out=[];
            for(let index=0;index<count;++index) {
                const header=new Uint8Array(HEADER),v=new DataView(header.buffer);
                header.set(enc.encode('PFT1'));header[4]=direction;v.setUint32(6,sequence);
                header[10]=index;header[11]=count;
                const cipher=await subtle.encrypt(params(header,sequence,index),key,body.subarray(index*CHUNK,(index+1)*CHUNK));
                out.push(cat(header,new Uint8Array(cipher)));
            }
            return out;
        },
        async open(packet,sequence) {
            check(packet instanceof Uint8Array&&packet.length>HEADER+TAG&&packet.length<=FRAME,'Packet limit');
            const header=packet.subarray(0,HEADER),v=new DataView(header.buffer,header.byteOffset,HEADER);
            check(header[0]===80&&header[1]===70&&header[2]===84&&header[3]===49&&header[4]===direction&&header[5]===0,'Protocol rejected');
            check(Number.isSafeInteger(sequence)&&sequence>=1&&sequence<=MAX_COMMANDS&&v.getUint32(6)===sequence,'Replay or sequence mismatch');
            const index=header[10],count=header[11],length=packet.length-HEADER-TAG;
            check(count>=1&&count<=MAX_FRAGMENTS&&index<count&&length<=CHUNK&&(index===count-1||length===CHUNK),'Fragment limit');
            const body=new Uint8Array(await subtle.decrypt(params(header,sequence,index),key,packet.subarray(HEADER)));
            return {index,count,body};
        }
    };
}

export {check,hex,unhex,random,isHex,validId,exact,REQUEST,RESPONSE};
