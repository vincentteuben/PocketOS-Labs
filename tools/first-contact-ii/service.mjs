// Fixed PocketOS contact service; the host never constructs or decodes NEITH frames.
const CAPACITY = 4096;
const MAX_SESSIONS = 2;
const TTL_MS = 120000;
const BROADCAST = 0xffffffffffffffffn;
const WASM_SHA = '8e10688e8394f2d7069e253c9eda7b79291db941b72ab28887020cf0b6710f48';
const CORE = 'fac3bce1d87224370fe5f2c042545f73f8de8db7';
const NEITH = '96804988a99f1d42095b894b96d19485ffdf7cf1';
const enc = new TextEncoder(), dec = new TextDecoder();
function check(ok, msg) { if (!ok) throw new Error(msg); }
function hex(x) { return Array.from(x, v=>v.toString(16).padStart(2,'0')).join(''); }
function valid(x) { return x>0n && x<BROADCAST; }
function format(x) { return x.toString(16).padStart(16,'0').toUpperCase().match(/../g).join(':'); }
function idBytes(x) { const b=new Uint8Array(8); new DataView(b.buffer).setBigUint64(0,x); return b; }
function cat(...xs) { const b=new Uint8Array(xs.reduce((n,x)=>n+x.length,0)); let at=0; for(const x of xs){b.set(x,at); at+=x.length;} return b; }
function equal(a,b) { return a.length===b.length && a.every((x,i)=>x===b[i]); }
function payload(type,remote,local,nonce) { return type===1?cat(enc.encode('PFC1'),Uint8Array.of(type),idBytes(remote)):cat(enc.encode('PFC1'),Uint8Array.of(type),idBytes(remote),idBytes(local),nonce); }
async function wire(b) { return {bytes:b.length,sha256:hex(new Uint8Array(await crypto.subtle.digest('SHA-256',b)))}; }
function packet(b) {
 check(b.length>=16&&b.length<=240,'Invalid native packet');
 const dv=new DataView(b.buffer,b.byteOffset,b.byteLength),source=dv.getBigUint64(0,true),destination=dv.getBigUint64(8,true);
 check(valid(source)&&(valid(destination)||destination===BROADCAST),'Invalid native address');
 return {source,destination,payload:b.subarray(16)};
}
export function createService(module, provider='cloudflare-worker') {
 const sessions=new Map(), issued=new Set();
 let instanceId;
 const boot = () => {
  let inbound=new Uint8Array(0), off=0, outgoing=[], clock=0;
  const start=performance.now();
  const names=WebAssembly.Module.imports(module).map(i=>i.module+'.'+i.name).sort().join(',');
  check(names==='rod_host.monotonic_us,rod_host.radio_rx,rod_host.radio_tx,rod_host.utc_date,rod_host.utc_seconds','Unexpected WASM imports');
  const w=new WebAssembly.Instance(module,{rod_host:{
   radio_tx:byte=>{if(!Number.isInteger(byte)||byte<0||byte>255||outgoing.length===CAPACITY)return 0;outgoing.push(byte);return 1;},
   radio_rx:()=>off===inbound.length?-1:inbound[off++],
   monotonic_us:()=>BigInt(Math.floor(performance.now()*1000)),
   utc_seconds:()=>BigInt(Math.floor(Date.now()/1000)),
   utc_date:seconds=>{const d=new Date(Number(seconds)*1000);return d.getUTCFullYear()*10000+(d.getUTCMonth()+1)*100+d.getUTCDate();}
  }}).exports;
  w.__wasm_call_ctors(); const coreStart=performance.now();
  let euid;
  for(let i=0;i<64;i++){const x=new DataView(crypto.getRandomValues(new Uint8Array(8)).buffer).getBigUint64(0);if(valid(x)&&!issued.has(x)){euid=x;break;}}
  check(euid,'EUID unavailable');issued.add(euid);if(issued.size>128)issued.delete(issued.values().next().value);
  check(w.rod_init(euid)===1,'Core boot failed');
  const ready=performance.now();
  const call=(op,args=[],data=new Uint8Array(0))=>{
   check(data.length<=768,'ABI input limit');
   new Uint8Array(w.memory.buffer).set(data,w.rod_input());
   check(w.rod_exec(op,data.length,...Array.from({length:6},(_,i)=>args[i]??0))===1,'Native operation failed');
   return {text:dec.decode(new Uint8Array(w.memory.buffer,w.rod_text(),w.rod_text_size())),bytes:new Uint8Array(w.memory.buffer,w.rod_data(),w.rod_data_size()).slice()};
  };
  for(const key of ['/IDENTITY/euid','/NEITH/address'])check(call(3,[],enc.encode(key)).text.includes(format(euid)), 'Registry EUID mismatch');
  const take=()=>{check(outgoing.length>0&&outgoing.length<=CAPACITY,'Invalid Radio transfer');const bytes=Uint8Array.from(outgoing);outgoing=[];return bytes;};
  return {euid, boot_ms:ready-start,core_boot_ms:ready-coreStart,
   hello:()=>{call(16,[],payload(1,euid));return take();},
   receive:bytes=>{check(off===inbound.length&&bytes.length>0&&bytes.length<=CAPACITY,'RX bound');inbound=bytes;off=0;for(let i=0;i<4;i++){call(17,[++clock]);if(off===inbound.length)break;}check(off===inbound.length,'Incomplete native RX');return packet(call(18).bytes);},
   send:(destination,data)=>{call(15,[Number(destination&0xffffffffn),Number(destination>>32n)],data);return take();}
  };
 };
 const response=(body,code=200,extra={})=>new Response(body,{status:code,headers:{'cache-control':'no-store','content-type':'application/octet-stream',...extra}});
 const meta=(req)=>({provider,colo:req.cf?.colo??null,worker_instance:instanceId,wasm_sha256:WASM_SHA,core_commit:CORE,neith_commit:NEITH});
 return {async fetch(req){
  const u=new URL(req.url);
  instanceId ??= hex(crypto.getRandomValues(new Uint8Array(16)));
  if(u.pathname==='/')return new Response('<!doctype html><meta charset=utf-8><title>PocketOS FIRST CONTACT II</title><style>body{background:#101820;color:#eee;font:18px system-ui;padding:40px}h1{color:#f4cd74}</style><h1>PocketOS FIRST CONTACT II</h1><p>Private, bounded WASM contact endpoint. No scheduled tasks, database or public radio ingress.</p>',{headers:{'content-type':'text/html;charset=utf-8','cache-control':'no-store'}});
  if(Date.now()>=Date.parse('2027-01-31T23:59:59Z'))return response('Test window closed',410);
  if(u.pathname==='/contact'&&req.headers.get('upgrade')?.toLowerCase()==='websocket'){
   const [client,server]=Object.values(new WebSocketPair());
   server.accept();
   let node=boot(), hello=node.hello(), finished=false, processing=false;
   const record={...meta(req),remote_euid:format(node.euid),booted_at:new Date().toISOString(),boot_ms:node.boot_ms,core_boot_ms:node.core_boot_ms};
   const stop=()=>{finished=true;node=null;clearTimeout(timer);};
   const timer=setTimeout(()=>{if(!finished){stop();server.close(1008,'Contact deadline');}},20000);
   server.addEventListener('close',stop);
   server.addEventListener('error',stop);
   server.addEventListener('message',async event=>{
    if(finished||processing||!node)return;
    processing=true;
    try{
     const data=event.data;
     const length=data instanceof ArrayBuffer?data.byteLength:ArrayBuffer.isView(data)?data.byteLength:data instanceof Blob?data.size:0;
     if(length<1||length>CAPACITY)throw new Error('Bounded binary Radio frame required');
     const bytes=data instanceof Blob?new Uint8Array(await data.arrayBuffer()):data instanceof ArrayBuffer?new Uint8Array(data):new Uint8Array(data.buffer,data.byteOffset,data.byteLength);
     if(finished||!node)return;
     const p=node.receive(bytes),nonce=p.payload.subarray(21);
     check(p.destination===node.euid&&p.source!==p.destination&&nonce.length===32&&equal(p.payload,payload(2,node.euid,p.source,nonce)),'Invalid native challenge');
     const reply=node.send(p.source,payload(3,node.euid,p.source,nonce));
     stop();
     const evidence={...record,local_euid:format(p.source),nonce:hex(nonce),responded_at:new Date().toISOString(),wire:{hello:await wire(hello),challenge:await wire(bytes),response:await wire(reply)},status:'responded'};
     console.log(JSON.stringify({event:'FIRST_CONTACT_II_RESPONDED',local_euid:evidence.local_euid,remote_euid:evidence.remote_euid,colo:evidence.colo,wire:evidence.wire}));
     server.send(JSON.stringify(evidence));server.send(reply);server.close(1000,'Contact complete');
    }catch(e){stop();server.close(1008,String(e.message).slice(0,100));}
   });
   server.send(JSON.stringify({...record,hello:await wire(hello)}));server.send(hello);
   return new Response(null,{status:101,webSocket:client});
  }
  if(provider!=='local-regression'||req.method!=='POST'||!['/boot','/challenge'].includes(u.pathname))return response('Not found',404);
  const sid=req.headers.get('x-pocketos-session');
  if(!sid||!/^[a-f0-9]{32}$/.test(sid))return response('Invalid session',400);
  for(const [key,state] of sessions)if(Date.now()>state.deadline)sessions.delete(key);
  try{
   if(u.pathname==='/boot'){
    if(sessions.has(sid)||sessions.size>=MAX_SESSIONS)return response('Busy',409);
    if(req.headers.get('content-length')!=='0')return response('Empty boot request required',400);
    const node=boot(), hello=node.hello(), record={...meta(req),remote_euid:format(node.euid),booted_at:new Date().toISOString(),boot_ms:node.boot_ms,core_boot_ms:node.core_boot_ms};
    sessions.set(sid,{node,hello,record,deadline:Date.now()+TTL_MS});
    return response(hello,200,{'x-pocketos-evidence':JSON.stringify({...record,hello:await wire(hello)})});
   }
   const state=sessions.get(sid);if(!state)return response('No live session in this isolate',409);
   const length=Number(req.headers.get('content-length'));if(!Number.isInteger(length)||length<1||length>CAPACITY)return response('Bounded length required',413);
   sessions.delete(sid); // single-use challenge; no replay, guest can be collected on completion
   const bytes=new Uint8Array(await req.arrayBuffer());check(bytes.length===length,'Length mismatch');
   const p=state.node.receive(bytes),nonce=p.payload.subarray(21);
   check(p.destination===state.node.euid&&p.source!==p.destination&&nonce.length===32&&equal(p.payload,payload(2,state.node.euid,p.source,nonce)),'Invalid native challenge');
   const reply=state.node.send(p.source,payload(3,state.node.euid,p.source,nonce));
   const record={...state.record,local_euid:format(p.source),nonce:hex(nonce),responded_at:new Date().toISOString(),wire:{hello:await wire(state.hello),challenge:await wire(bytes),response:await wire(reply)},status:'responded'};
   console.log(JSON.stringify({event:'FIRST_CONTACT_II_RESPONDED',remote_euid:record.remote_euid,local_euid:record.local_euid,colo:record.colo,wire:record.wire}));
   return response(reply,200,{'x-pocketos-evidence':JSON.stringify(record)});
  }catch(e){sessions.delete(sid);return response('Contact failed: '+String(e.message).slice(0,120),422);}
 }};
}
