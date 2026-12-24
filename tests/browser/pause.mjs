// Whatever is open over the game stops the world, and closing it lets it go on.
import {open,ready} from './lib.mjs'; const wait=ms=>new Promise(r=>setTimeout(r,ms));
const {b,g}=await open(undefined,1366,768); let bad=0; g.removeAllListeners('console');
await ready(g); await g.evaluate(()=>localStorage.setItem('fracture-settings','render_scale 0.4\nauto_scale 0\n')); await g.reload(); await ready(g); await g.click('#go'); await wait(500);
const st=async()=>JSON.parse(await g.evaluate(()=>Module.ccall('fr_state','string',[],[]))), so=async()=>JSON.parse(await g.evaluate(()=>FractureSound.state()));
const check=(n,ok,...x)=>{ console.log(ok?'ok  ':'FAIL',n,...x.map(v=>typeof v==='string'?v:JSON.stringify(v))); if(!ok) bad++; };
const until=async(f,get=st,ms=20000)=>{ const t=Date.now(); let s; do { s=await get(); if(f(s)) return s; await wait(100);} while(Date.now()-t<ms); return s; };
const key=async k=>{ await g.keyboard.press(k,{delay:150}); await wait(300); };
for(const [k,name] of [['m','the map'],['q','the Q picker'],['Tab','the menu'],['j','the job board']]) {
  await g.evaluate(()=>{Module.ccall('fr_scene',null,['string'],['City gate']); Module._fr_unfreeze();}); await wait(500);
  // In the middle of a jump: the player hangs in the air until it is closed.
  let a; for(let i=0;i<12;i++){ await g.keyboard.down('Space'); await until(s=>s.y>0.45,st,1500); await g.keyboard.press(k,{delay:60}); await g.keyboard.up('Space'); a=await until(s=>s.menu===1,st,3000); if(a.y>0.3) break; await g.keyboard.press(k,{delay:150}); await wait(700); }
  await wait(300); a=await st(); await wait(2500); const c=await st(); check(name+' stops everything',a.menu===1&&a.y>0.3&&c.y===a.y&&c.clock===a.clock,a.y,c.y,a.clock,c.clock);
  const q=await so(); check('and it is quiet',Object.keys(q.loops).length===0,q.loops);
  await key(k); const e=await until(s=>s.y<0.2); check('closing it goes on where it was',e.menu===0&&e.y<0.2&&e.clock>c.clock,e.y); }
console.log(bad,'failed'); await b.close(); process.exit(bad?1:0);
