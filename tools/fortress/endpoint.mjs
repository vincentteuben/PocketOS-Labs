//
//  FORTRESS — pinned mutual identity, native NEITH, sealed admin and receipts.
//
import {Guest,Supervisor,parse,CUTOFF,SESSION_MS,MAX_OPS,CORE,NEITH} from '../permanent-contact/supervisor.mjs';
import {Inbox,tx,rx,newId} from '../radio-admin/protocol.mjs';
import {check,exact,isHex,validId,hex,random,identity,ephemeral,digest,sign,verify,sessionKeys,channel,REQUEST,RESPONSE} from './crypto.mjs';
import {verifyRelease} from './release.mjs';

export const HANDSHAKE_MS=10000;
const ZERO='0'.repeat(64);

export async function trust(config) {
    check(exact(config,['serverPublic','controllerPublic','releasePublic','releaseDigest','signedRelease']),'Invalid trust configuration');
    const server=await identity(config.serverPublic),controller=await identity(config.controllerPublic),releaseSigner=await identity(config.releasePublic);
    check(new Set([server.fingerprint,controller.fingerprint,releaseSigner.fingerprint]).size===3&&
        server.euid!==controller.euid,'Identity roles must be separate');
    const {release,slots}=await verifyRelease(config.signedRelease,config.releasePublic,config.releaseDigest);
    return {server,controller,release,slots};
}
function signedShape(value) {return exact(value,['body','signature'])&&isHex(value.signature,64);}
async function signed(who,name,body) {return {body,signature:await sign(who.signKey,name,body)};}
async function checked(who,name,value) {
    check(signedShape(value),'Invalid signed message');
    await verify(who.verifyKey,name,value.body,value.signature);
    return value.body;
}

function channels(keys,transcript,controller,mailbox) {
    return {request:channel({key:keys.request,transcript,source:controller,destination:mailbox,direction:REQUEST}),
        response:channel({key:keys.response,transcript,source:mailbox,destination:controller,direction:RESPONSE})};
}

export function validateResult(result,request,server,slots) {
    check(result&&result.id===request.id&&result.op===request.op&&typeof result.ok==='boolean'&&
        result.state?.euid===server.euid&&isHex(result.boot_id,12)&&result.core===CORE&&result.neith===NEITH,
        'Response correlation or target mismatch');
    const active=result.state.active;
    check(active==='A'||active==='B','Invalid reported firmware slot');
    const slot=slots[active];
    check(result.revision===slot.revision&&result.sha256===slot.sha256&&result.bytes===slot.bytes,'Unapproved firmware reported');
}

export async function auditReceipt(server,session,release,previous,sequence,request,result) {
    const body={session,release,previous,sequence,request:await digest(request),result:await digest(result),
        target:server.euid,boot:result.boot_id};
    const head=await digest(body);
    return {head,entry:body,signature:await sign(server.signKey,'audit',body)};
}

export async function verifyReceipt(server,receipt,session,release,previous,sequence,request,result) {
    check(exact(receipt,['head','entry','signature'])&&isHex(receipt.head,32),'Invalid receipt');
    const entry=receipt.entry;
    check(exact(entry,['session','release','previous','sequence','request','result','target','boot'])&&
        entry.session===session&&entry.release===release&&entry.previous===previous&&entry.sequence===sequence&&
        entry.target===server.euid&&entry.boot===result.boot_id&&
        entry.request===await digest(request)&&entry.result===await digest(result)&&receipt.head===await digest(entry),'Audit chain mismatch');
    await verify(server.verifyKey,'audit',entry,receipt.signature);
    return receipt.head;
}

export class FortressHost {
    // Module bytes were signature/hash-verified by the offline packager.
    // The host imports precompiled immutable modules; no runtime WASM uploads.
    static async create(modules,config,secret) {
        const trusted=await trust(config);
        const server=await identity(config.serverPublic,secret);
        check(server.signKey&&modules.A instanceof WebAssembly.Module&&modules.B instanceof WebAssembly.Module,'Missing trusted host modules/key');
        return new FortressHost(modules,{...trusted,server});
    }
    constructor(modules,trusted) {this.modules=Object.freeze({A:modules.A,B:modules.B});this.trusted=trusted;}

    async begin() {
        check(Date.now()<CUTOFF,'Free window closed');
        const started=Date.now(),{server,controller,release}=this.trusted;
        let mailbox;do{mailbox=newId();}while(mailbox===server.euid||mailbox===controller.euid);
        const eph=await ephemeral();
        const body={type:'FORTRESS_CHALLENGE',version:1,server:server.fingerprint,controller:controller.fingerprint,
            release,target:server.euid,mailbox,nonce:hex(random(32)),ephemeral:eph.publicKey};
        const challenge=await signed(server,'challenge',body);
        const challengeHash=await digest(body);
        let used=false;
        return {challenge,accept:async proof=>{
            check(!used&&Date.now()-started<HANDSHAKE_MS&&Date.now()<CUTOFF,'Handshake expired or consumed');used=true;
            const p=await checked(controller,'proof',proof);
            check(exact(p,['type','challenge','ephemeral'])&&p.type==='FORTRESS_PROOF'&&p.challenge===challengeHash&&isHex(p.ephemeral,65),'Wrong handshake proof');
            const transcript=await digest({challenge:body,proof:p});
            const keys=await sessionKeys(eph.privateKey,p.ephemeral,transcript);
            // No WASM guest exists before the independent controller signature
            // has been checked against this fresh challenge.
            const endpoint=new FortressSession(this.modules,this.trusted,mailbox,transcript,keys);
            const ready=await signed(server,'ready',{type:'FORTRESS_READY',transcript});
            return {endpoint,ready};
        }};
    }
}

class FortressSession {
    constructor(modules,{server,controller,release,slots},mailbox,transcript,keys) {
        this.server=server;this.controller=controller;this.release=release;this.transcript=transcript;
        this.target=new Supervisor(modules,slots,{euid:server.euid,active:'A',previous:null});
        this.mailbox=new Guest(modules.A,slots.A,mailbox);
        const c=channels(keys,transcript,controller.euid,mailbox);
        this.inbox=new Inbox(c.request);this.outgoing=c.response;
        this.head=ZERO;this.failed=false;this.started=Date.now();
    }
    async transfer(wire) {
        check(!this.failed,'Closed Fortress session');
        try {
            check(Date.now()<CUTOFF&&Date.now()-this.started<SESSION_MS&&this.target.count<MAX_OPS,'Session expired or capped');
            const received=await this.inbox.push(rx(this.mailbox,this.controller.euid,wire));
            if(!received)return [];
            const {sequence,value}=received,request=parse(JSON.stringify(value));
            check(request.id===sequence&&request.op!=='HELLO','Invalid Fortress command');
            const result=this.target.execute(request);
            const audit=await auditReceipt(this.server,this.transcript,this.release,this.head,sequence,request,result);
            this.head=audit.head;
            const frames=await this.outgoing.seal(sequence,{result,audit});
            return frames.map(frame=>tx(this.mailbox,this.controller.euid,frame));
        } catch(e) {this.failed=true;throw e;}
    }
}

export async function controllerHandshake(config,secret,challenge) {
    const trusted=await trust(config),{server,release,slots}=trusted;
    const controller=await identity(config.controllerPublic,secret);
    check(controller.signKey,'Missing controller secret');
    const b=await checked(server,'challenge',challenge);
    check(exact(b,['type','version','server','controller','release','target','mailbox','nonce','ephemeral'])&&
        b.type==='FORTRESS_CHALLENGE'&&b.version===1&&b.server===server.fingerprint&&
        b.controller===controller.fingerprint&&b.release===release&&b.target===server.euid&&
        validId(b.mailbox)&&b.mailbox!==server.euid&&b.mailbox!==controller.euid&&isHex(b.nonce,32)&&isHex(b.ephemeral,65),'Challenge binding rejected');
    const eph=await ephemeral();
    const p={type:'FORTRESS_PROOF',challenge:await digest(b),ephemeral:eph.publicKey};
    const proof=await signed(controller,'proof',p);
    const transcript=await digest({challenge:b,proof:p});
    const keys=await sessionKeys(eph.privateKey,b.ephemeral,transcript);
    let used=false;
    return {proof,finish:async (ready,module)=>{
        check(!used,'Handshake already consumed');used=true;
        const r=await checked(server,'ready',ready);
        check(exact(r,['type','transcript'])&&r.type==='FORTRESS_READY'&&r.transcript===transcript,'Ready binding rejected');
        return new FortressController(module,slots,controller,server,release,b.mailbox,transcript,keys);
    }};
}

class FortressController {
    constructor(module,slots,identity,server,release,mailbox,transcript,keys) {
        this.guest=new Guest(module,slots.A,identity.euid);this.slots=slots;this.identity=identity;this.server=server;
        this.release=release;this.mailbox=mailbox;this.transcript=transcript;
        const c=channels(keys,transcript,identity.euid,mailbox);
        this.outgoing=c.request;this.inbox=new Inbox(c.response);
        this.seq=0;this.pending=null;this.head=ZERO;this.failed=false;
    }
    async send(op,args={}) {
        check(!this.failed&&!this.pending&&this.seq<MAX_OPS,'Closed, busy or capped');
        const id=this.seq+1,request=parse(JSON.stringify({id,op,...args}));
        check(request.id===id&&request.op===op&&op!=='HELLO','Invalid request');
        this.seq=id;this.pending=request;
        try{return (await this.outgoing.seal(id,request)).map(part=>tx(this.guest,this.mailbox,part));}
        catch(e){this.failed=true;throw e;}
    }
    async receive(wire) {
        check(!this.failed&&this.pending,'Unsolicited response');
        try {
            const received=await this.inbox.push(rx(this.guest,this.mailbox,wire));
            if(!received)return null;
            const {sequence,value}=received,request=this.pending;
            check(exact(value,['result','audit']),'Invalid response');
            const {result,audit}=value;
            check(sequence===request.id,'Response sequence mismatch');
            validateResult(result,request,this.server,this.slots);
            this.head=await verifyReceipt(this.server,audit,this.transcript,this.release,this.head,sequence,request,result);
            this.pending=null;
            return {result,audit};
        } catch(e){this.failed=true;throw e;}
    }
}
