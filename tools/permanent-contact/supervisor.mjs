// =============================================================================
// PERMANENT CONTACT — bounded supervisor and actual freestanding WASM guest
// No host shell, filesystem, uploaded firmware or privileged ABI extension.
// =============================================================================
export const CORE='fac3bce1d87224370fe5f2c042545f73f8de8db7';
export const NEITH='96804988a99f1d42095b894b96d19485ffdf7cf1';
export const CUTOFF=Date.parse('2027-01-31T23:00:00Z'); // before February CET
export const MAX_OPS=64;
export const SESSION_MS=5*60*1000;
const enc=new TextEncoder(), dec=new TextDecoder();
const empty=new Uint8Array();
const check=(condition,message)=>{if(!condition) throw Error(message);};
const hex=x=>Array.from(x,v=>v.toString(16).padStart(2,'0')).join('');
const bytes=x=>Uint8Array.from(x.match(/../g)||[],v=>parseInt(v,16));
const randomHex=n=>hex(crypto.getRandomValues(new Uint8Array(n)));
const format=id=>id.toUpperCase().match(/../g).join(':');
const idValid=id=>typeof id==='string'&&/^[0-9a-f]{16}$/.test(id)&&id!=='0000000000000000'&&id!=='ffffffffffffffff';
const slot=x=>x==='A'||x==='B';
const exact=(v,keys)=>v&&typeof v==='object'&&!Array.isArray(v)&&Object.keys(v).length===keys.length&&keys.every(k=>Object.hasOwn(v,k));
export const DEMO='50564d311000180000000f00170017000900000100000009040001000000000a0000000004000000';

export function resumeState(value) {
    if(value===null) {
        let id;do{id=randomHex(8);}while(!idValid(id));
        return {euid:id,active:'A',previous:null};
    }
    check(exact(value,['euid','active','previous'])&&idValid(value.euid)&&slot(value.active)&&
        (value.previous===null||slot(value.previous)&&value.previous!==value.active),'Invalid resume state');
    return {...value};
}

export function parse(text) {
    check(typeof text==='string'&&enc.encode(text).length<=4096,'Request too large');
    const r=JSON.parse(text);
    check(r&&Number.isSafeInteger(r.id)&&r.id>0&&r.id<=MAX_OPS+1&&typeof r.op==='string','Invalid envelope');
    const fields={TODO_ADD:['title'],TODO_SET:['task','state'],TODO_REMOVE:['task'],HELLO:['resume'],REGISTRY:['path'],VM_LOAD:['hex'],UPDATE:['slot']};
    const none=['TODO_LIST','PING','INFO','UPTIME','LOG','VM_STATUS','VM_START','VM_TICK','VM_STOP','VM_OUTPUT','RESTART','REBOOT','ROLLBACK','RADIO'];
    check(none.includes(r.op)||Object.hasOwn(fields,r.op),'Unsupported operation');
    check(exact(r,['id','op',...(fields[r.op]??[])]),'Unexpected or missing field');
    if(r.op==='HELLO') {if(r.resume!==null) resumeState(r.resume);}
    if(r.op==='REGISTRY') check(typeof r.path==='string'&&/^\/[A-Za-z0-9_./-]{0,58}$/.test(r.path),'Invalid registry path');
    if(r.op==='VM_LOAD') check(typeof r.hex==='string'&&/^(?:[0-9a-f]{2}){16,768}$/i.test(r.hex),'Invalid PVM payload');
    if(r.op==='UPDATE') check(slot(r.slot),'Unknown firmware slot');
    if(r.op==='TODO_ADD') check(typeof r.title==='string'&&r.title.length>=1&&r.title.length<=24&&
        !/[^\x20-\x7e]/.test(r.title)&&r.title.trim().length,'Invalid TODO title');
    if(r.op==='TODO_SET'||r.op==='TODO_REMOVE') check(Number.isSafeInteger(r.task)&&r.task>=1&&r.task<=0xffffffff,'Invalid TODO ID');
    if(r.op==='TODO_SET') check(['PENDING','RUNNING','DONE','FAILED'].includes(r.state),'Invalid TODO state');
    return r;
}

// RADIO ADMIN has already authenticated and correlated this request before
// dispatch. The managed guest owns the list; the supervisor stores no tasks.
function todoCall(g,r) {
    const action={TODO_ADD:1,TODO_LIST:2,TODO_SET:3,TODO_REMOVE:4}[r.op];
    const states=['PENDING','RUNNING','DONE','FAILED'];
    let data=empty;
    if(action===1) data=enc.encode(r.title);
    if(action===3||action===4) {
        data=new Uint8Array(action===3?5:4);
        new DataView(data.buffer).setUint32(0,r.task,true);
        if(action===3)data[4]=states.indexOf(r.state);
    }
    const raw=g.call(21,data,[action]);
    if(!raw.ok)return {ok:false,text:'TODO unsupported by this firmware or registry unavailable'};
    const b=bytes(raw.hex),v=new DataView(b.buffer),status=['OK','INVALID','FULL','MISSING','EXHAUSTED'][b[0]];
    check(status,'Malformed native TODO status');
    const todo={status};
    if(status!=='OK')check(b.length===1,'Malformed TODO error');
    else if(action===1) {
        check(b.length===5,'Malformed TODO ID');todo.id=v.getUint32(1,true);
    } else if(action===2) {
        todo.items=[];
        for(let i=1;i<b.length;) {
            check(i+6<=b.length,'Incomplete TODO item');
            const length=b[i+5],state=states[b[i+4]];
            check(length>=1&&length<=24&&i+6+length<=b.length&&state&&todo.items.length<6,'Malformed TODO item');
            todo.items.push({id:v.getUint32(i,true),state,title:dec.decode(b.subarray(i+6,i+6+length))});
            i+=6+length;
        }
    } else check(b.length===1,'Malformed TODO result');
    return {ok:status==='OK',text:'TODO '+status,todo};
}

export class Guest {
    constructor(module,meta,id) {
        this.id=id;this.meta=meta;this.in=[];this.out=[];this.seq=0;
        const start=performance.now();
        const imports=WebAssembly.Module.imports(module).map(i=>i.kind+':'+i.module+'.'+i.name).sort().join(',');
        check(imports==='function:rod_host.monotonic_us,function:rod_host.radio_rx,function:rod_host.radio_tx,function:rod_host.utc_date,function:rod_host.utc_seconds','Unexpected WASM imports');
        this.w=new WebAssembly.Instance(module,{rod_host:{
            monotonic_us:()=>BigInt(Math.floor(performance.now()*1000)),
            utc_seconds:()=>BigInt(Math.floor(Date.now()/1000)),
            utc_date:s=>{const d=new Date(Number(s)*1000);return d.getUTCFullYear()*10000+(d.getUTCMonth()+1)*100+d.getUTCDate();},
            radio_rx:()=>this.in.length?this.in.shift():-1,
            radio_tx:b=>{if(this.out.length>=4096||!Number.isInteger(b)||b<0||b>255)return 0;this.out.push(b);return 1;}
        }}).exports;
        this.w.__wasm_call_ctors();
        check(this.w.rod_init(BigInt('0x'+id))===1,'Core boot failed');
        this.revision=typeof this.w.pc_revision==='function'?this.w.pc_revision():1;
        check(this.revision===meta.revision,'Firmware executable revision mismatch');
        for(const path of ['/IDENTITY/euid','/NEITH/address']) {
            const result=this.call(3,enc.encode(path));
            check(result.ok&&result.text.includes(format(id)),'Native identity mismatch');
        }
        check(this.call(1).ok,'Core readiness failed');
        this.bootId=randomHex(12);this.bootTime=Date.now();this.bootMs=performance.now()-start;
        this.program=null;
    }

    call(code,data=empty,args=[]) {
        check(data.length<=768,'ABI input limit');
        const w=this.w;
        new Uint8Array(w.memory.buffer).set(data,w.rod_input());
        const ok=w.rod_exec(code,data.length,...Array.from({length:6},(_,i)=>args[i]??0))===1;
        const text=dec.decode(new Uint8Array(w.memory.buffer,w.rod_text(),w.rod_text_size()));
        const dataOut=new Uint8Array(w.memory.buffer,w.rod_data(),w.rod_data_size()).slice();
        return {ok,text,hex:hex(dataOut)};
    }

    takeRadio() {const b=Uint8Array.from(this.out);this.out=[];return b;}
    feedRadio(b) {check(this.in.length===0&&b.length<=4096,'Radio queue limit');this.in=Array.from(b);}
    tickRadio() {for(let i=0;i<8;i++){check(this.call(17,empty,[++this.seq]).ok,'NEITH tick failed');if(!this.in.length)break;}check(!this.in.length,'Radio incomplete');}
}

export class Supervisor {
    constructor(modules,manifest,resume=null) {
        this.modules=modules;this.manifest=manifest;this.state=resumeState(resume);
        this.events=[];this.count=0;this.started=Date.now();this.lastId=0;
        this.guest=this.boot(this.state.active);
        this.record('BOOT','Guest instantiated');
    }

    boot(name) {return new Guest(this.modules[name],this.manifest[name],this.state.euid);}

    status() {
        const g=this.guest;
        return {state:{...this.state},euid:format(this.state.euid),boot_id:g.bootId,boot_at:new Date(g.bootTime).toISOString(),
            uptime_ms:Math.max(0,Date.now()-g.bootTime),boot_ms:g.bootMs,revision:g.revision,
            sha256:g.meta.sha256,bytes:g.meta.bytes,core:CORE,neith:NEITH,vm:g.call(4).text,
            releases:this.manifest,session_limit:MAX_OPS-this.count};
    }

    record(op,message) {
        this.events.push({time:new Date().toISOString(),op,message});
        if(this.events.length>32)this.events.shift();
    }

    replace(target,previous,op) {
        // Candidate must boot and attest its native revision before commit.
        // On any failure the live old instance and slot are untouched.
        const old=this.guest;
        try {
            const candidate=this.boot(target);
            check(candidate.w.memory!==old.w.memory&&candidate.bootId!==old.bootId,'Not a fresh guest');
            this.guest=candidate;this.state.active=target;this.state.previous=previous;
            this.record(op,'Verified candidate committed');
            return {ok:true,text:'Fresh WASM guest booted'};
        } catch(e) {
            this.record(op,'Candidate rejected; previous guest retained');
            return {ok:false,text:'Automatic rollback: '+String(e.message).slice(0,180)};
        }
    }

    radio() {
        // A bounded actual NEITH exchange, using only the two native guests
        // to encode/decode frames. Host moves opaque bytes, never executes them.
        let peerId;do{peerId=randomHex(8);}while(!idValid(peerId)||peerId===this.state.euid);
        const peer=new Guest(this.modules.A,this.manifest.A,peerId);
        const g=this.guest, nonce=crypto.getRandomValues(new Uint8Array(16));
        const send=(a,b,data)=>{
            const address=BigInt('0x'+b.id);
            check(a.call(15,data,[Number(address&0xffffffffn),Number(address>>32n)]).ok,'Native TX failed');
            const wire=a.takeRadio();check(wire.length>0,'No radio bytes');
            b.feedRadio(wire);b.tickRadio();
            const p=b.call(18);check(p.ok&&p.hex.length===2*(16+data.length),'No native packet');
            const raw=bytes(p.hex),v=new DataView(raw.buffer);
            check(v.getBigUint64(0,true)===BigInt('0x'+a.id)&&v.getBigUint64(8,true)===address&&hex(raw.subarray(16))===hex(data),'Native packet mismatch');
            return wire.length;
        };
        // Flush only this isolated diagnostic guest's outbound queue.
        g.takeRadio();
        const t=performance.now(),tx=send(peer,g,nonce),rx=send(g,peer,nonce);
        return {ok:true,text:'Native NEITH challenge/response verified',radio:{tx,rx,peer:format(peerId),roundtrip_ms:performance.now()-t}};
    }

    execute(r) {
        check(Date.now()<CUTOFF&&Date.now()-this.started<SESSION_MS,'Session expired');
        check(r.id===this.lastId+1&&this.count<MAX_OPS,'Sequence or command limit');
        this.lastId=r.id;this.count++;
        let result;
        const g=this.guest;
        switch(r.op) {
        case 'TODO_ADD':case 'TODO_LIST':case 'TODO_SET':case 'TODO_REMOVE':result=todoCall(g,r);break;
        case 'PING':result=g.call(1);break;
        case 'INFO':result=g.call(0);break;
        case 'UPTIME':result={ok:true,text:'Actual guest uptime '+Math.max(0,Date.now()-g.bootTime)+' ms'};break;
        case 'REGISTRY':result=g.call(3,enc.encode(r.path));break;
        case 'LOG':result={ok:true,text:'Current session audit',events:this.events.slice()};break;
        case 'VM_STATUS':result=g.call(4);break;
        case 'VM_LOAD':result=g.call(6,bytes(r.hex));g.program=result.ok?r.hex:null;break;
        case 'VM_START':result=g.call(7);break;
        case 'VM_TICK':result=g.call(8);break;
        case 'VM_STOP':result=g.call(9);break;
        case 'VM_OUTPUT':result=g.call(13);break;
        case 'RESTART':{
            if(!g.program){result={ok:false,text:'Load a PVM program first'};break;}
            const stop=g.call(9);
            const load=g.call(6,bytes(g.program));
            result=load.ok?g.call(7):load;
            if(!result.ok)g.program=null;
            if(result.ok)result.text='PVM stopped/reloaded/started (same Core boot). '+result.text;
            break;
        }
        case 'REBOOT':result=this.replace(this.state.active,this.state.previous,r.op);break;
        case 'UPDATE':result=r.slot===this.state.active?{ok:false,text:'Slot already active'}:this.replace(r.slot,this.state.active,r.op);break;
        case 'ROLLBACK':result=this.state.previous===null?{ok:false,text:'No previous firmware'}:this.replace(this.state.previous,this.state.active,r.op);break;
        case 'RADIO':result=this.radio();break;
        default:throw Error('Unsupported operation');
        }
        if(!['REBOOT','UPDATE','ROLLBACK','LOG'].includes(r.op))this.record(r.op,result.ok?'PASS':'Rejected by guest or supervisor');
        return {id:r.id,op:r.op,...result,...this.status()};
    }
}
