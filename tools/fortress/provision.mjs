#!/usr/bin/env node
//
//  Offline provisioning; private keys never enter the packaged Worker.
//
import {mkdirSync,writeFileSync,readFileSync,copyFileSync,statSync} from 'node:fs';
import {dirname,resolve} from 'node:path';
import {fileURLToPath,pathToFileURL} from 'node:url';
import {identityPair,signer,digest,check,hash,identity,exact,isHex} from './crypto.mjs';
import {signRelease,verifyRelease,MAX_FIRMWARE} from './release.mjs';
import {trust,verifyReceipt,validateResult} from './endpoint.mjs';
import {Guest} from '../permanent-contact/supervisor.mjs';

const here=dirname(fileURLToPath(import.meta.url));
export function readSecret(path) {
    check((statSync(path).mode&0o077)===0,'Private key file must be owner-only (0600)');
    return readFileSync(path,'utf8').trim();
}
const readPublic=p=>readFileSync(p,'utf8').trim();
const json=p=>JSON.parse(readFileSync(p,'utf8'));
const writeJson=(p,v)=>writeFileSync(p,JSON.stringify(v,null,2)+'\n',{flag:'wx',mode:0o600});
function wasm(p) {
    check(statSync(p).size<=MAX_FIRMWARE,'Firmware too large');
    return readFileSync(p);
}
export async function provision(args) {
    const [op,...a]=args;
    if(op==='keygen'&&a.length===1) {
        const pair=await identityPair();
        writeFileSync(a[0]+'.key',pair.privateKey+'\n',{flag:'wx',mode:0o600});
        writeFileSync(a[0]+'.pub',pair.publicKey+'\n',{flag:'wx',mode:0o644});
        return {publicKey:pair.publicKey,fingerprint:(await identity(pair.publicKey)).fingerprint};
    }
    if(op==='sign'&&a.length===4) {
        const [A,B,signingKey,out]=a;
        const signed=await signRelease({A:wasm(A),B:wasm(B)},await signer(readSecret(signingKey)));
        writeJson(out,signed);
        return {releaseDigest:await digest(signed.manifest)};
    }
    if(op==='pack'&&a.length===8) {
        const [A,B,manifestPath,releaseDigest,serverPub,controllerPub,releasePub,out]=a;
        const config={serverPublic:readPublic(serverPub),controllerPublic:readPublic(controllerPub),
            releasePublic:readPublic(releasePub),releaseDigest,signedRelease:json(manifestPath)};
        const binaries={A:wasm(A),B:wasm(B)};
        const {server,slots}=await trust(config);
        await verifyRelease(config.signedRelease,config.releasePublic,releaseDigest,binaries);
        // Verify real executable ABI and revision before shipping either slot.
        for(const name of ['A','B'])new Guest(new WebAssembly.Module(binaries[name]),slots[name],server.euid);
        mkdirSync(out); // refuse to overwrite a previously approved package
        for(const name of ['A','B'])writeFileSync(resolve(out,name+'.wasm'),binaries[name],{flag:'wx'});
        writeJson(resolve(out,'config.json'),config);
        writeFileSync(resolve(out,'config.mjs'),'export default '+JSON.stringify(config)+';\n',{flag:'wx'});
        for(const dir of ['fortress','radio-admin','permanent-contact'])mkdirSync(resolve(out,dir));
        for(const name of ['crypto.mjs','release.mjs','endpoint.mjs','route.mjs'])copyFileSync(resolve(here,name),resolve(out,'fortress',name));
        copyFileSync(resolve(here,'../radio-admin/protocol.mjs'),resolve(out,'radio-admin/protocol.mjs'));
        copyFileSync(resolve(here,'../permanent-contact/supervisor.mjs'),resolve(out,'permanent-contact/supervisor.mjs'));
        writeFileSync(resolve(out,'index.js'),"import A from './A.wasm';\nimport B from './B.wasm';\nimport config from './config.mjs';\nimport {fortressService} from './fortress/route.mjs';\nexport default fortressService({A,B},config);\n",{flag:'wx'});
        return {releaseDigest,target:server.euid,bytes:slots.A.bytes+slots.B.bytes};
    }
    if(op==='audit-verify'&&(a.length===2||a.length===3)) {
        const [cfg,log,expected]=a,{server,release,slots}=await trust(json(cfg));
        check(statSync(log).size<=2*1024*1024,'Audit log limit');
        const records=readFileSync(log,'utf8').trim().split('\n').map(l=>JSON.parse(l));
        check(records.length>=1&&records.length<=64,'Audit length');
        let previous='0'.repeat(64),sequence=0;
        const session=records[0]?.audit?.entry?.session;
        check(isHex(session,32)&&(!expected||isHex(expected,32)),'Invalid audit session/checkpoint');
        for(const record of records) {
            check(exact(record,['request','result','audit']),'Invalid audit record');
            const {request,result,audit}=record;
            check(request.id===++sequence,'Audit sequence');
            validateResult(result,request,server,slots);
            previous=await verifyReceipt(server,audit,session,release,previous,sequence,request,result);
        }
        check(!expected||expected===previous,'Audit checkpoint mismatch (truncation or wrong chain)');
        return {verified:sequence,head:previous,expectedHeadChecked:!!expected,target:server.euid};
    }
    throw Error('Usage: keygen PREFIX | sign A.wasm B.wasm SIGNER.key SIGNED.json | pack A.wasm B.wasm SIGNED.json RELEASE_DIGEST SERVER.pub CONTROLLER.pub SIGNER.pub OUT | audit-verify CONFIG.json AUDIT.jsonl [EXPECTED_HEAD]');
}
if(process.argv[1]&&pathToFileURL(resolve(process.argv[1])).href===import.meta.url) {
    try{console.log(JSON.stringify(await provision(process.argv.slice(2))));}
    catch(e){console.error(String(e.message).slice(0,200));process.exitCode=1;}
}
