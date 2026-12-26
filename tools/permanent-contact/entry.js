import A from './A.wasm';
import B from './B.wasm';
import manifest from './manifest.mjs';
import {service} from './permanent-contact/service.mjs';
import page from './page.mjs';

export default service({A,B},manifest,page);
