// With real keys: a wall between two regions breaks, so does a bush and a boulder on a slope, and whoever runs out of the map is turned round without ever meeting a wall.
import {open,ready} from './lib.mjs';
const wait=ms=>new Promise(r=>setTimeout(r,ms)); let bad=0;
const {b,g}=await open(undefined,1366,620); g.removeAllListeners('console'); await ready(g);
await g.evaluate(()=>{localStorage.clear(); localStorage.setItem('fracture-settings','render_scale 0.4\nauto_scale 0\n');}); await g.reload(); await ready(g); await g.click('#go'); await wait(800);
const st=async()=>JSON.parse(await g.evaluate(()=>Module.ccall('fr_state','string',[],[])));
const ok=(v,what,more='')=>{console.log(v?'ok  ':'FAIL',what,more); if(!v) bad++;};
const until=async(f,ms)=>{const t=Date.now(); let c; do{c=await st(); if(f(c)) return c; await wait(150);}while(Date.now()-t<ms); return c;};
const go=async s=>{await g.evaluate(n=>{Module.ccall('fr_scene',null,['string'],[n]); Module._fr_unfreeze();},s); await wait(1500);};
let c;
await g.keyboard.press('1',{delay:200}); await wait(300);
// District wall from outside, the bush and the boulder are found by hammering what stands at these spots.
for(const [what,scene] of [['the wall of the industrial district','spot 20 0 80 0 -0.05'],['the hedge of the valley','spot 340.4 0 -200 -1.57 -0.05'],['the railing by the sea','spot 500 0 152.6 3.14 -0.42']]){
 await go(scene); const w0=(await st()).gone; for(let i=0;i<14;i++){ await g.keyboard.press('f',{delay:200}); await wait(500); c=await st(); if(c.gone>w0) break; } ok(c.gone>w0,what+' breaks',c.gone-w0); await g.screenshot({path:`w-${what.split(' ')[1]}.png`}); }
await go('spot -300 0 -470 1.5708 0'); await g.keyboard.down('Shift'); await g.keyboard.down('w'); c=await until(c=>/open country/.test(c.message),240000); await g.screenshot({path:'w-out.png'}); ok(/open country/.test(c.message),'far outside it says so',`${c.x.toFixed(0)} ${c.z.toFixed(0)}`);
await wait(20000); c=await st(); await g.keyboard.up('w'); await g.keyboard.up('Shift'); ok(c.x<-400&&c.x>-460,'and nobody gets further',c.x.toFixed(0));
console.log(bad?bad+' failed':'all passed'); await b.close(); process.exit(bad?1:0);
