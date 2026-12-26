import {Supervisor,parse,CUTOFF,MAX_OPS,SESSION_MS} from './supervisor.mjs';
import {radioRoute} from '../radio-admin/route.mjs';

// Auth is enforced by owner-private Sites; the same-origin check prevents
// cross-site WebSocket hijacking. Never deploy with a public audience.
export function service(modules,manifest,page) {
    let sessions=0;
    const radio=radioRoute(modules,manifest);
    const headers={'cache-control':'no-store','x-content-type-options':'nosniff',
        'content-security-policy':"default-src 'none'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; connect-src 'self' wss:; base-uri 'none'; form-action 'none'; frame-ancestors 'self'"};
    const reply=(body,status=200,extra={})=>new Response(body,{status,headers:{...headers,...extra}});
    return {async fetch(req) {
        const url=new URL(req.url);
        if(Date.now()>=CUTOFF)return reply('Free experiment window closed',410);
        if(url.pathname==='/'&&req.method==='GET')return reply(page,200,{'content-type':'text/html;charset=utf-8'});
        if(url.pathname==='/radio-admin')return radio(req,reply);
        if(url.pathname!=='/admin'||req.method!=='GET'||req.headers.get('upgrade')?.toLowerCase()!=='websocket')return reply('Not found',404);
        if(req.headers.get('origin')!==url.origin)return reply('Origin denied',403);
        if(sessions>=2)return reply('Busy',429);
        const [client,server]=Object.values(new WebSocketPair());
        server.accept();sessions++;
        let node=null,closed=false,processing=false;
        const stop=()=>{if(closed)return;closed=true;node=null;sessions--;clearTimeout(timer);};
        const close=(code,reason)=>{stop();server.close(code,reason);};
        const timer=setTimeout(()=>close(1000,'Bounded session expired'),SESSION_MS);
        const send=value=>server.send(JSON.stringify(value));
        server.addEventListener('close',stop);
        server.addEventListener('error',stop);
        server.addEventListener('message',event=>{
            if(closed)return;
            if(processing){close(1008,'Commands must be sequential');return;}
            processing=true;
            try {
                if(Date.now()>=CUTOFF) {close(1000,'Free window closed');return;}
                const r=parse(event.data);
                if(!node) {
                    if(r.op!=='HELLO'||r.id!==1)throw Error('HELLO required');
                    node=new Supervisor(modules,manifest,r.resume);node.lastId=1;
                    send({id:1,op:'HELLO',ok:true,text:'Remote WASM booted',...node.status()});
                } else {
                    if(r.op==='HELLO')throw Error('Already booted');
                    const result=node.execute(r);
                    send(result);
                    if(node.count>=MAX_OPS)close(1000,'Command budget exhausted');
                }
            } catch(e) {
                send({ok:false,error:String(e.message).slice(0,200)});
                close(1008,'Rejected request');
            } finally {processing=false;}
        });
        return new Response(null,{status:101,webSocket:client});
    }};
}
