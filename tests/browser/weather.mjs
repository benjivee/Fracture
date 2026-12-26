import {open,ready,press as ui} from './lib.mjs';
const wait=ms=>new Promise(r=>setTimeout(r,ms));
const {b,g}=await open(undefined,1100,768); let bad=0;
await ready(g); await g.evaluate(l=>localStorage.setItem('fracture-settings',`render_scale ${l}\nauto_scale 0\n`),process.argv[2]==='speed'?0.8:0.4); await g.reload(); await ready(g); await g.click('#go'); await wait(500);
const st=async()=>JSON.parse(await g.evaluate(()=>Module.ccall('fr_state','string',[],[]))), so=async()=>JSON.parse(await g.evaluate(()=>FractureSound.state()));
const check=(n,ok,...x)=>{ console.log(ok?'ok  ':'FAIL',n,...x.map(v=>typeof v==='string'?v:JSON.stringify(v))); if(!ok) bad++; };
const until=async(f,get=st,ms=30000)=>{ const t=Date.now(); let s; do { s=await get(); if(f(s)) return s; await wait(200);} while(Date.now()-t<ms); return s; };
const go=async n=>{ await g.evaluate(n=>{Module.ccall('fr_scene',null,['string'],[n]); Module._fr_unfreeze();},n); await wait(400); };
const click=async(x,y)=>{ await g.mouse.move(x,y,{steps:3}); await wait(400); await g.mouse.down(); await wait(300); await g.mouse.up(); await wait(600); };
if(process.argv[2]!=='speed'){
let s=await st(); check('the first day starts clear, and the weather may change',s.weather==='Clear'&&s.weatherChanges===1,s.weather);
await go('City gate'); await g.keyboard.press('Tab',{delay:200}); await wait(900); await ui(g,'World'); await g.screenshot({path:'w-menu.png'});
await ui(g,'Storm'); s=await st(); check('the Storm button',s.weather==='Storm',s.weather);
await g.screenshot({path:'w-menu2.png'}); await g.keyboard.press('Tab',{delay:200});
s=await until(s=>s.rain>0.05,st,150000); check('clouds first, then the rain begins',s.rain>0.05,s.rain);
await go('Storm@City gate'); let q=await until(s=>s.loops.Rain>0.2,so); check('rain can be heard',q.loops.Rain>0.2,q.loops);
{ const from=(await st()).clock, t=Date.now(); do { await wait(500); q=await so(); s=await st(); } while(!(q.heard.Thunder>0)&&s.clock-from<120&&Date.now()-t<600000); }   // two minutes by the clock of the game
; check('thunder',q.heard.Thunder>0,q.heard);
await g.keyboard.press('Tab',{delay:200}); await wait(600); await g.keyboard.press('Tab',{delay:200}); await wait(600); 
check('it is kept',(await g.evaluate(()=>localStorage.getItem('fracture-settings'))).includes('weather 3'));
await g.reload(); await ready(g); await g.click('#go'); await wait(800); s=await st(); check('and is there after a reload',s.weather==='Storm'&&s.rain>0.5,s.weather,s.rain);
} else {
// How much longer a picture takes. There is no graphics chip here, so only the comparison counts.
for(const n of ['Clear','Rain','Storm','Fog','Snow']) { await g.evaluate(n=>Module.ccall('fr_scene',null,['string'],[n+'@City gate']),n); await wait(1200);
  console.log('    ',n,await g.evaluate(async()=>{ const o=requestAnimationFrame; let k=0; const t=performance.now(); while(performance.now()-t<4000){ await new Promise(r=>o(r)); k++; } return ((performance.now()-t)/k).toFixed(0)+' ms a picture'; })); }
}
await b.close(); console.log(bad?bad+' failed':'all passed'); process.exit(bad?1:0);
