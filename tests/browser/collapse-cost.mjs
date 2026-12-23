import {open,ready} from './lib.mjs';
const {b,g}=await open('http://localhost:8123/game',240,140); await ready(g); await g.mouse.click(120,40);
const c=await g.createCDPSession(); await c.send('Emulation.setCPUThrottlingRate',{rate:4});
for(const s of ['Street corner','Skyline tower','charges','lean']){
 console.log(s,'x4', await g.evaluate(async s=>{Module.ccall('fr_scene',null,['string'],[s]); 
  Module._fr_unfreeze();
  const o=requestAnimationFrame,out=[]; let t=[]; window.requestAnimationFrame=f=>o(x=>{const a=performance.now(); f(x); t.push(performance.now()-a);});
  for(let i=0;i<8;i++){ t=[]; await new Promise(r=>setTimeout(r,1000)); t.sort((a,b)=>a-b); const st=JSON.parse(Module.ccall('fr_state','string',[],[])); out.push([t.length,+t[t.length>>1].toFixed(1),+t.at(-1).toFixed(0),st.moving,+st.physMs.toFixed(1)].join('/')); }
  window.requestAnimationFrame=o; return 'frames/median ms/worst ms/moving/physics ms: '+out.join('  '); },s)); }
await b.close();
