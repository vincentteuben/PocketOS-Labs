import {Endpoint,bootstrap} from './endpoint.mjs';
import {MAX_FRAGMENTS,check} from './protocol.mjs';
import {CUTOFF,SESSION_MS,MAX_OPS} from '../permanent-contact/supervisor.mjs';

// Owner-private Sites is the authentication boundary for key provisioning.
// After bootstrap, WSS carries only native opaque Radio byte streams.
export function radioRoute(modules,manifest) {
    let sessions=0;
    return (req,reply)=>{
        if(req.method!=='GET'||req.headers.get('upgrade')?.toLowerCase()!=='websocket')return reply('Not found',404);
        if(req.headers.get('origin')!==new URL(req.url).origin)return reply('Origin denied',403);
        if(Date.now()>=CUTOFF)return reply('Free experiment window closed',410);
        if(sessions>=1)return reply('Busy',429);
        const [client,server]=Object.values(new WebSocketPair());
        server.accept();sessions++;
        let endpoint=null,closed=false,queued=0,chain=Promise.resolve();
        const stop=()=>{if(closed)return;closed=true;endpoint=null;sessions--;clearTimeout(timer);};
        const close=(code,reason)=>{if(closed)return;stop();server.close(code,reason);};
        const timer=setTimeout(()=>close(1000,'Bounded radio session expired'),SESSION_MS);
        server.addEventListener('close',stop);
        server.addEventListener('error',stop);
        server.addEventListener('message',event=>{
            if(closed)return;
            const data=event.data;
            const length=typeof data==='string'?data.length:data instanceof ArrayBuffer?data.byteLength:ArrayBuffer.isView(data)?data.byteLength:data instanceof Blob?data.size:0;
            if(length<1||length>4096||queued>=MAX_FRAGMENTS){close(1008,'Radio input rejected');return;}
            queued++;
            // Crypto is asynchronous; serialize all fragments, enforce queue cap.
            chain=chain.then(async()=>{
                try {
                    if(closed)return;
                    check(Date.now()<CUTOFF,'Free window closed');
                    if(!endpoint) {
                        const opened=await Endpoint.open(modules,manifest,bootstrap(data));
                        if(closed)return;
                        endpoint=opened.endpoint;
                        server.send(JSON.stringify(opened.ready)); // one TLS key provisioning record
                    } else {
                        check(typeof data!=='string','Only native Radio bytes after bootstrap');
                        const raw=data instanceof Blob?new Uint8Array(await data.arrayBuffer()):
                            data instanceof ArrayBuffer?new Uint8Array(data):ArrayBuffer.isView(data)?new Uint8Array(data.buffer,data.byteOffset,data.byteLength):null;
                        check(raw!==null,'Invalid Radio byte stream');
                        const frames=await endpoint.transfer(raw);
                        if(closed)return;
                        for(const frame of frames)server.send(frame);
                        if(endpoint.target.count>=MAX_OPS)close(1000,'Command budget exhausted');
                    }
                } catch {
                    // No key, request, exception detail or unauthenticated
                    // command result is exposed on the transport.
                    close(1008,'Radio authentication or protocol rejected');
                } finally {queued--;}
            });
        });
        return new Response(null,{status:101,webSocket:client});
    };
}
