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
for(const [from,to] of [['entry.js','index.js'],['service.mjs','service.mjs'],['supervisor.mjs','supervisor.mjs']])
    copyFileSync(resolve(source,from),resolve(output,to));
writeFileSync(resolve(output,'page.mjs'),'export default '+JSON.stringify(readFileSync(resolve(source,'index.html'),'utf8'))+';\n');
