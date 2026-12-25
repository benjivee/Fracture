// Disasters from the Q picker with real clicks: each starts, does damage, is heard, and ends or can be stopped.
import {open,ready,press as ui} from './lib.mjs'; const wait=ms=>new Promise(r=>setTimeout(r,ms));
const only=process.argv[2], big=process.argv[3], {b,g}=await open(undefined,big?1280:1100,big?720:640); let bad=0; g.removeAllListeners('console');
await ready(g); await g.evaluate(s=>localStorage.setItem('fracture-settings','render_scale '+s+'\nauto_scale 0\n'),big?1:0.4); await g.reload(); await ready(g); await g.click('#go'); await wait(500);
const st=async()=>JSON.parse(await g.evaluate(()=>Module.ccall('fr_state','string',[],[]))), so=async()=>JSON.parse(await g.evaluate(()=>FractureSound.state()));
const check=(n,ok,...x)=>{ console.log(ok?'ok  ':'FAIL',n,...x.map(v=>typeof v==='string'?v:JSON.stringify(v))); if(!ok) bad++; };
const until=async(f,get=st,ms=25000)=>{ const t=Date.now(); let s; do { s=await get(); if(f(s)) return s; await wait(150);} while(Date.now()-t<ms); return s; };
const go=async n=>{ await g.evaluate(n=>{Module.ccall('fr_scene',null,['string'],[n]); Module._fr_unfreeze();},n); await wait(600); };
const shot=n=>g.screenshot({path:n+'.png'});
const start=async(k,name)=>{ await g.keyboard.press('q',{delay:150}); await wait(600); if(k===0&&!only) await shot('d-picker'); await ui(g,'Disasters'); if(k===0&&!only) await shot('d-picker'); await ui(g,['Tornado','Earthquake','Meteor','Meteor shower','Stop it'][k]); const s=await until(s=>s.disaster!==''||s.menu===0&&k===4,st,5000); await wait(200); return s; };
let s,a,q; await until(s=>s.waiting===0,so,40000);
if(!only||only==='m'){ await go('City gate'); a=await st(); s=await start(2); check('a meteor from the picker',s.disaster==='Meteor',s.message); await wait(big?1500:300); await shot('d-meteor0'); q=await until(s=>s.loops.Booster>0.05,so,8000); check('it can be heard coming',q.loops.Booster>0.05,q.loops);
 s=await until(s=>s.disaster==='',st,40000); await shot('d-meteor1'); s=await until(s=>s.gone>a.gone+30,st,8000); check('and hits hard',s.gone>a.gone+30,s.gone-a.gone); await wait(2500); await shot('d-meteor2'); }
if(!only||only==='q'){ await go('City gate'); a=await st(); s=await start(1); check('an earthquake',s.disaster==='Earthquake',s.message); q=await until(s=>s.loops.Rumble>0.2,so); check('rumbles',q.loops.Rumble>0.2,q.loops);
 s=await until(s=>s.gone>a.gone+60,st,60000); check('and brings buildings down',s.gone>a.gone+60,s.gone-a.gone); await wait(1500); await shot('d-quake'); s=await start(4); s=await until(s=>s.disaster==='',st,15000); check('it can be stopped',s.disaster==='',s.disaster); }
if(!only||only==='t'){ await go(big?'spot 170 0.2 36 0.55 0.25':'City gate'); a=await st(); s=await start(0); check('a tornado',s.disaster==='Tornado',s.message); await wait(big?11000:4000); await shot('d-tornado0'); s=await until(s=>s.gone>a.gone+60,st,90000); check('tears a building apart',s.gone>a.gone+60,s.gone-a.gone); q=await so(); check('and roars',q.loops.Wind>0.2,q.loops); await shot('d-tornado1');
 await g.keyboard.down('g'); s=await until(s=>s.disaster===''&&s.gone<a.gone+5,st,20000); await g.keyboard.up('g'); check('rebuilding ends it',s.disaster===''&&s.gone<a.gone+5,s.gone); }
await b.close(); console.log(bad?bad+' failed':'all passed'); process.exit(bad?1:0);
