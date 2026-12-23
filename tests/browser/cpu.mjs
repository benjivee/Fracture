import {open,ready} from './lib.mjs';
const {b,g}=await open('http://localhost:8123/game',320,200); await ready(g); await g.mouse.click(150,60);
const c=await g.createCDPSession();
for(const r of [1,4]){ await c.send('Emulation.setCPUThrottlingRate',{rate:r});
 await g.evaluate(()=>{Module.ccall('fr_scene',null,['string'],['impact']);Module.ccall('fr_scene',null,['string'],['play'])});
 console.log('slowdown x'+r, await g.evaluate(async()=>{const o=requestAnimationFrame; const t=[]; window.requestAnimationFrame=f=>o(s=>{const a=performance.now(); f(s); t.push(performance.now()-a);}); await new Promise(r=>setTimeout(r,6000)); window.requestAnimationFrame=o; t.sort((a,b)=>a-b); return {frames:t.length, median:t[t.length>>1], p95:t[Math.floor(t.length*.95)]};})); }
await b.close();
