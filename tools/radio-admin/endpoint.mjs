// =============================================================================
// RADIO ADMIN — out-of-band management radio and independent target WASM
// A separate native mailbox keeps NEITH sequence state through target reboots.
// =============================================================================
import {Guest,Supervisor,parse,resumeState,CUTOFF,SESSION_MS,MAX_OPS} from '../permanent-contact/supervisor.mjs';
import {channel,Inbox,REQUEST,RESPONSE,check,hex,random,newId,validId,exact,tx,rx,isHex} from './protocol.mjs';

export function bootstrap(text) {
    check(typeof text==='string'&&text.length<=512,'Bootstrap text required');
    const b=JSON.parse(text);
    check(exact(b,['type','controller','resume'])&&b.type==='RADIO_HELLO'&&validId(b.controller),'Invalid bootstrap');
    if(b.resume!==null)resumeState(b.resume);
    return b;
}

export class Endpoint {
    static async open(modules,manifest,request) {
        const target=new Supervisor(modules,manifest,request.resume);
        check(request.controller!==target.state.euid,'Controller/target identity collision');
        let id;do{id=newId();}while(id===request.controller||id===target.state.euid);
        const mailbox=new Guest(modules.A,manifest.A,id);
        const conf={key:hex(random(32)),session:hex(random(16))};
        const incoming=await channel({...conf,source:request.controller,destination:id,direction:REQUEST});
        const outgoing=await channel({...conf,source:id,destination:request.controller,direction:RESPONSE});
        const e=new Endpoint();
        Object.assign(e,{target,mailbox,inbox:new Inbox(incoming),outgoing,controller:request.controller,started:Date.now()});
        // Provisioned once via owner-authenticated TLS, never persisted or put
        // in a NEITH packet. Neither status nor admin results use this channel.
        return {endpoint:e,ready:{type:'RADIO_READY',...conf,controller:e.controller,mailbox:id,target:target.state.euid}};
    }

    async transfer(wire) {
        check(Date.now()<CUTOFF&&Date.now()-this.started<SESSION_MS&&this.target.count<MAX_OPS,'Session expired or command budget');
        const received=await this.inbox.push(rx(this.mailbox,this.controller,wire));
        if(!received)return [];
        const {sequence,value}=received;
        // Only the authenticated, reassembled native NEITH payload reaches
        // existing validated supervisor dispatch. No direct WSS JSON execution.
        const request=parse(JSON.stringify(value));
        check(request.id===sequence&&request.op!=='HELLO','Radio command sequence mismatch');
        const result=this.target.execute(request);
        // HMAC covers both the reply and the managed guest identity / revision.
        const frames=await this.outgoing.seal(sequence,{...result,mailbox:this.mailbox.id,controller:this.controller});
        return frames.map(frame=>tx(this.mailbox,this.controller,frame));
    }
}

export function validReady(b,controller) {
    check(exact(b,['type','key','session','controller','mailbox','target'])&&b.type==='RADIO_READY'&&
        b.controller===controller&&isHex(b.key,32)&&isHex(b.session,16)&&
        validId(b.mailbox)&&validId(b.target)&&b.mailbox!==b.target&&b.mailbox!==controller&&b.target!==controller,'Invalid RADIO_READY');
    return b;
}

export async function controller(module,manifest,identity,ready) {
    const b=validReady(ready,identity),g=new Guest(module,manifest,identity);
    const conf={key:b.key,session:b.session};
    const outgoing=await channel({...conf,source:identity,destination:b.mailbox,direction:REQUEST});
    const inbound=await channel({...conf,source:b.mailbox,destination:identity,direction:RESPONSE});
    const inbox=new Inbox(inbound);
    let seq=0,pending=null;
    return {
        guest:g,
        async send(op,args={}) {
            check(pending===null&&seq<MAX_OPS,'Command pending or budget exhausted');
            const n=++seq,request=parse(JSON.stringify({id:n,op,...args}));
            check(request.id===n&&request.op===op&&op!=='HELLO','Invalid radio request');
            pending={id:n,op};
            return (await outgoing.seal(n,request)).map(part=>tx(g,b.mailbox,part));
        },
        async receive(wire) {
            check(pending!==null,'Unsolicited response');
            const complete=await inbox.push(rx(g,b.mailbox,wire));
            if(!complete)return null;
            const r=complete.value;
            check(complete.sequence===pending.id&&r.id===pending.id&&r.op===pending.op&&
                typeof r.ok==='boolean'&&r.controller===identity&&r.mailbox===b.mailbox&&r.state?.euid===b.target,'Response correlation or target mismatch');
            pending=null;
            return r;
        }
    };
}
