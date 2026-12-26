// =============================================================================
// Build the identical private Worker payload from the pinned original artifact.
// The Site project/audience are configured separately by the owner.
// =============================================================================
import {mkdirSync,writeFileSync,readFileSync,copyFileSync} from 'node:fs';
import {dirname,resolve} from 'node:path';
import {fileURLToPath} from 'node:url';
import {prepare} from './releases.mjs';
const source=dirname(fileURLToPath(import.meta.url));
const [, ,input,output]=process.argv;
if(!input||!output)throw Error('Usage: node package.mjs PINNED_WASM OUTPUT_SERVER_DIR');
mkdirSync(output,{recursive:true});
prepare(input,output,true);
mkdirSync(resolve(output,'permanent-contact'),{recursive:true});
mkdirSync(resolve(output,'radio-admin'),{recursive:true});
for(const [from,to] of [['entry.js','index.js'],['service.mjs','permanent-contact/service.mjs'],['supervisor.mjs','permanent-contact/supervisor.mjs']])
    copyFileSync(resolve(source,from),resolve(output,to));
for(const name of ['protocol.mjs','endpoint.mjs','route.mjs'])
    copyFileSync(resolve(source,'../radio-admin',name),resolve(output,'radio-admin',name));
writeFileSync(resolve(output,'page.mjs'),'export default '+JSON.stringify(readFileSync(resolve(source,'index.html'),'utf8'))+';\n');
