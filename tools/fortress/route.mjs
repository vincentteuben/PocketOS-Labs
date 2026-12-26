//
//  FORTRESS private Worker surface: one route, no legacy downgrade.
//
import {FortressHost,HANDSHAKE_MS} from './endpoint.mjs';
import {MAX_FRAGMENTS,check} from './crypto.mjs';
import {CUTOFF,SESSION_MS,MAX_OPS} from '../permanent-contact/supervisor.mjs';

export const WIRE_BYTES=4096, MAX_IN=512*1024, MAX_OUT=1024*1024, MAX_FRAMES=2048;
export class Gate {
    constructor(now=()=>performance.now()) {this.now=now;this.window=now();this.attempts=0;this.active=false;}
    acquire() {
        const now=this.now();
        if(now-this.window>=60000){this.window=now;this.attempts=0;}
        if(this.active||this.attempts>=6)return false;
        this.attempts++;this.active=true;return true;
    }
    release() {this.active=false;}
}

export class Budget {
    constructor(){this.in=0;this.out=0;this.frames=0;}
    take(direction,n) {
        check((direction==='in'||direction==='out')&&Number.isSafeInteger(n)&&n>=1&&n<=WIRE_BYTES,'Wire size');
        this[direction]+=n;this.frames++;
        check(this.in<=MAX_IN&&this.out<=MAX_OUT&&this.frames<=MAX_FRAMES,'Session wire budget');
    }
}

export function fortressService(modules,config) {
    const gate=new Gate();
    let host=null;
    const respond=(text,status)=>new Response(text,{status,headers:{
        'cache-control':'no-store','x-content-type-options':'nosniff',
        'content-security-policy':"default-src 'none'; frame-ancestors 'none'; base-uri 'none'"
    }});
    return {async fetch(req,env={}) {
        const url=new URL(req.url);
        if(url.pathname!=='/fortress'||req.method!=='GET'||req.headers.get('upgrade')?.toLowerCase()!=='websocket')
            return respond('Not found',404);
        if(req.headers.get('origin')!==url.origin)return respond('Origin denied',403);
        if(Date.now()>=CUTOFF)return respond('Free experiment window closed',410);
        if(!env||typeof env.FORTRESS_IDENTITY_PKCS8!=='string'||!env.FORTRESS_IDENTITY_PKCS8)return respond('Fortress not provisioned',503);
        if(!gate.acquire())return respond('Busy',429);
        // Owner-private hosting remains mandatory; the controller also proves
        // its separately pinned identity before the first guest boots.
        let pair;
        try {
            if(!host)host=await FortressHost.create(modules,config,env.FORTRESS_IDENTITY_PKCS8);
            pair=new WebSocketPair();
        } catch {gate.release();return respond('Fortress not provisioned',503);}
        const [client,server]=Object.values(pair);
        const budget=new Budget();
        let pending=null,endpoint=null,closed=false,queued=0,chain;
        const stop=()=>{if(closed)return;closed=true;pending=null;endpoint=null;clearTimeout(timer);clearTimeout(handshake);gate.release();};
        const close=(code,reason)=>{if(!closed){stop();server.close(code,reason);}};
        const timer=setTimeout(()=>close(1000,'Bounded session expired'),SESSION_MS);
        const handshake=setTimeout(()=>close(1008,'Handshake expired'),HANDSHAKE_MS);
        try {server.accept();}catch {stop();return respond('Fortress unavailable',503);}
        const send=value=>{
            const n=typeof value==='string'?new TextEncoder().encode(value).length:value.byteLength;
            budget.take('out',n);server.send(value);
        };
        chain=host.begin().then(p=>{
            if(closed)return;pending=p;send(JSON.stringify(p.challenge));
        }).catch(()=>close(1008,'Fortress rejected'));
        server.addEventListener('close',stop);
        server.addEventListener('error',stop);
        server.addEventListener('message',event=>{
            if(closed)return;
            const data=event.data;
            try {
                const n=typeof data==='string'?new TextEncoder().encode(data).length:
                    data instanceof ArrayBuffer?data.byteLength:ArrayBuffer.isView(data)?data.byteLength:data instanceof Blob?data.size:0;
                budget.take('in',n);check(queued<MAX_FRAGMENTS,'Queue limit');
            } catch {close(1008,'Fortress rejected');return;}
            queued++;
            chain=chain.then(async()=>{
                try {
                    if(closed)return;
                    check(Date.now()<CUTOFF,'Free window closed');
                    if(!endpoint) {
                        check(pending&&typeof data==='string','Expected controller proof');
                        const opened=await pending.accept(JSON.parse(data));pending=null;
                        if(closed)return;
                        endpoint=opened.endpoint;clearTimeout(handshake);
                        send(JSON.stringify(opened.ready));return;
                    }
                    check(typeof data!=='string','Native ciphertext only');
                    const raw=data instanceof Blob?new Uint8Array(await data.arrayBuffer()):
                        data instanceof ArrayBuffer?new Uint8Array(data):ArrayBuffer.isView(data)?
                        new Uint8Array(data.buffer,data.byteOffset,data.byteLength):null;
                    check(raw,'Invalid wire type');
                    const frames=await endpoint.transfer(raw);
                    if(closed)return;
                    for(const frame of frames)send(frame);
                    if(endpoint.target.count>=MAX_OPS)close(1000,'Command budget exhausted');
                } catch {close(1008,'Fortress rejected');}
                finally {queued--;}
            });
        });
        return new Response(null,{status:101,webSocket:client});
    }};
}
