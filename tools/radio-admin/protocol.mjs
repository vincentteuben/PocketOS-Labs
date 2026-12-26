// =============================================================================
// RADIO ADMIN v1 — authenticated application envelopes over native NEITH
// The key is provisioned only on the owner-authorized TLS control connection.
// Native Radio bytes never carry the key. HMAC covers actual NEITH addresses.
// =============================================================================
export const MAX_PAYLOAD=224;
const HEADER=28,TAG=32,CHUNK=MAX_PAYLOAD-HEADER-TAG;
export const MAX_MESSAGE=8192,MAX_FRAGMENTS=Math.ceil(MAX_MESSAGE/CHUNK);
export const REQUEST=1,RESPONSE=2;
const enc=new TextEncoder(),dec=new TextDecoder('utf-8',{fatal:true});
const magic=enc.encode('PRA1');
export const check=(v,m)=>{if(!v)throw Error(m);};
export const hex=b=>Array.from(b,v=>v.toString(16).padStart(2,'0')).join('');
export const unhex=s=>Uint8Array.from(s.match(/../g)||[],v=>parseInt(v,16));
export const random=n=>crypto.getRandomValues(new Uint8Array(n));
export const newId=()=>{let x;do{x=hex(random(8));}while(!validId(x));return x;};
export const validId=x=>typeof x==='string'&&/^[0-9a-f]{16}$/.test(x)&&x!=='0000000000000000'&&x!=='ffffffffffffffff';
export const isHex=(s,n)=>typeof s==='string'&&s.length===2*n&&/^[0-9a-f]+$/.test(s);
export const exact=(v,keys)=>v&&typeof v==='object'&&!Array.isArray(v)&&Object.keys(v).length===keys.length&&keys.every(k=>Object.hasOwn(v,k));
const cat=(...parts)=>{const a=new Uint8Array(parts.reduce((n,b)=>n+b.length,0));let at=0;for(const b of parts){a.set(b,at);at+=b.length;}return a;};
const equal=(a,b)=>a.length===b.length&&a.every((x,i)=>x===b[i]);
const cryptoKey=key=>crypto.subtle.importKey('raw',key,{name:'HMAC',hash:'SHA-256'},false,['sign','verify']);

export async function channel({key,session,source,destination,direction}) {
    check(isHex(key,32)&&isHex(session,16)&&validId(source)&&validId(destination)&&source!==destination,'Invalid key/session/address');
    check(direction===REQUEST||direction===RESPONSE,'Invalid direction');
    const k=await cryptoKey(unhex(key)),salt=unhex(session);
    // Canonical big-endian addresses are additionally authenticated; incoming
    // addresses are independently checked against the real native packet.
    const aad=cat(enc.encode('PocketOS Radio Admin v1\0'),unhex(source),unhex(destination));
    return {
        async seal(sequence,value) {
            check(Number.isSafeInteger(sequence)&&sequence>=1&&sequence<=64,'Sequence bound');
            const body=enc.encode(JSON.stringify(value));
            check(body.length>0&&body.length<=MAX_MESSAGE,'Message bound');
            const count=Math.ceil(body.length/CHUNK),out=[];
            for(let index=0;index<count;++index) {
                const header=new Uint8Array(HEADER),dv=new DataView(header.buffer);
                header.set(magic);header[4]=direction;header[5]=0;dv.setUint32(6,sequence);
                header[10]=index;header[11]=count;header.set(salt,12);
                const packet=cat(header,body.subarray(index*CHUNK,(index+1)*CHUNK));
                const tag=new Uint8Array(await crypto.subtle.sign('HMAC',k,cat(aad,packet)));
                out.push(cat(packet,tag));
            }
            return out;
        },
        async open(packet,sequence) {
            check(packet instanceof Uint8Array&&packet.length>HEADER+TAG&&packet.length<=MAX_PAYLOAD,'Envelope size');
            const part=packet.subarray(0,-TAG),tag=packet.subarray(-TAG);
            check(await crypto.subtle.verify('HMAC',k,tag,cat(aad,part)),'HMAC authentication failed');
            const dv=new DataView(part.buffer,part.byteOffset,part.byteLength);
            check(equal(part.subarray(0,4),magic)&&part[4]===direction&&part[5]===0&&equal(part.subarray(12,28),salt),'Domain, session or direction mismatch');
            check(dv.getUint32(6)===sequence,'Replay or sequence mismatch');
            const index=part[10],count=part[11],body=part.subarray(HEADER);
            check(count>=1&&count<=MAX_FRAGMENTS&&index<count&&body.length<=CHUNK&&(index===count-1||body.length===CHUNK),'Fragment bound');
            return {index,count,body};
        }
    };
}

export class Inbox {
    constructor(auth) {this.auth=auth;this.sequence=1;this.parts=[];this.count=0;this.bytes=0;}
    async push(packet) {
        const part=await this.auth.open(packet,this.sequence);
        check(part.index===this.parts.length&&(!this.count||this.count===part.count),'Out-of-order or duplicate fragment');
        this.count=part.count;this.parts.push(part.body);this.bytes+=part.body.length;
        check(this.bytes<=MAX_MESSAGE,'Reassembly limit');
        if(this.parts.length!==this.count)return null;
        const sequence=this.sequence++,value=JSON.parse(dec.decode(cat(...this.parts)));
        this.parts=[];this.count=0;this.bytes=0;
        return {sequence,value};
    }
}

// One native unicast per envelope fragment. No host construction of Radio frames.
export function tx(guest,dest,payload) {
    check(validId(dest)&&dest!==guest.id&&payload instanceof Uint8Array&&payload.length>0&&payload.length<=MAX_PAYLOAD,'TX bounds');
    guest.takeRadio(); // discard incidental discovery from a prior tick
    const a=BigInt('0x'+dest);
    check(guest.call(15,payload,[Number(a&0xffffffffn),Number(a>>32n)]).ok,'Native unicast failed');
    const raw=guest.takeRadio();check(raw.length>0&&raw.length<=4096,'Native Radio TX bound');
    return raw;
}

// One native packet, with the expected source and destination; no broadcasts.
export function rx(guest,source,wire) {
    check(validId(source)&&source!==guest.id&&wire instanceof Uint8Array&&wire.length>0&&wire.length<=4096,'RX bounds');
    guest.feedRadio(wire);guest.tickRadio();
    const p=guest.call(18);check(p.ok&&p.hex.length>32&&p.hex.length<=2*(16+MAX_PAYLOAD),'Missing native packet');
    const b=unhex(p.hex),v=new DataView(b.buffer);
    check(v.getBigUint64(0,true)===BigInt('0x'+source)&&v.getBigUint64(8,true)===BigInt('0x'+guest.id),'Unexpected native source or destination');
    check(guest.call(18).hex==='','Multiple native packets in one transfer');
    return b.subarray(16);
}
