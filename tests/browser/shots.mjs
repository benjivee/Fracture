import {open,ready} from './lib.mjs'; const names=process.argv.slice(2);
const {b,g}=await open(); await ready(g); await g.screenshot({path:'cover.png'});
await g.evaluate(()=>document.getElementById('cover').hidden=true);
for(const n of names){ await g.evaluate(n=>Module.ccall('fr_scene',null,['string'],[n]),n); await new Promise(r=>setTimeout(r,2500)); await g.screenshot({path:n+'.png'}); }
await b.close();
