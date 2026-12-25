// Red Canyon and Frost Peak in a real browser: reached over the map, the flood and the avalanche from the picker, the lift, the snow gun, a recording.
import {open,ready,press as ui} from './lib.mjs'; const wait=ms=>new Promise(r=>setTimeout(r,ms));
const {b,g}=await open(undefined,1100,640); let bad=0; g.removeAllListeners('console'); g.on('console',m=>/abort|exception|GL_INVALID|error:/i.test(m.text())&&(bad++,console.log('FAIL',m.text().slice(0,300))));
await ready(g); await g.evaluate(()=>localStorage.setItem('fracture-settings','render_scale 0.4\nauto_scale 0\n')); await g.reload(); await ready(g); await g.click('#go'); await wait(500);
const st=async()=>JSON.parse(await g.evaluate(()=>Module.ccall('fr_state','string',[],[]))), so=async()=>JSON.parse(await g.evaluate(()=>FractureSound.state()));
const check=(n,ok,...x)=>{ console.log(ok?'ok  ':'FAIL',n,...x.map(v=>typeof v==='string'?v:JSON.stringify(v))); if(!ok) bad++; };
const until=async(f,ms=25000,get=st)=>{ const t=Date.now(); let s; do { s=await get(); if(f(s)) return s; await wait(150);} while(Date.now()-t<ms); return s; };
const shot=n=>g.screenshot({path:n+'.png'}), key=async k=>{ await g.keyboard.press(k,{delay:150}); await wait(500); };
const travel=async n=>{ await key('m'); let s=await until(s=>s.map===1&&s.mapPins[n]); const p=s.mapPins[n]; await g.mouse.move(p[0],p[1],{steps:3}); await wait(500); await g.mouse.click(p[0],p[1],{delay:200}); return until(s=>s.map===0); };
const start=async name=>{ await key('q'); await ui(g,'Disasters'); await ui(g,name); return until(s=>s.menu===0,8000); };
let s,a,q; await until(s=>s.waiting===0,40000,so);
await travel('Canyon town'); s=await until(s=>s.region==='Red Canyon',6000); check('the map leads to the desert town',s.region==='Red Canyon',s.region,s.pos||s.feet); a=s; await wait(800); await shot('w-town');
await key('q'); await ui(g,'Start recording'); s=await until(s=>s.taping===1,8000); check('recording',s.taping===1); await key('q').catch(()=>{}); s=await st(); if(s.menu) await key('Escape');
s=await start('Break the dam'); s=await until(s=>s.flood===1,30000); check('the dam breaks',s.flood===1,s.message);
q=await until(q=>q.loops.Rain>0.05&&q.loops.Rumble>0.05,60000,so); check('the water can be heard',q.loops.Rain>0.05,q.loops);
s=await until(s=>s.wetTown>0.5,420000); check('the water reaches the town',s.wetTown>0.5,s.wetTown,'lake',s.lakeTop); await shot('w-flood'); await wait(4000); s=await st(); check('and tears at it',s.gone>a.gone+60,s.gone-a.gone);
await key('q'); await ui(g,'Stop recording'); await wait(500); await g.click('#askno').catch(()=>{}); await wait(500); s=await st(); if(s.menu) { await g.keyboard.press('q',{delay:150}); await wait(400); }
await key('y'); s=await until(s=>s.replay>=0,8000); check('the flood can be watched again',s.replayEnd>200,s.replayEnd); await key('x'); await key('x'); await key('x'); await wait(1500); await shot('w-again'); await key('q'); s=await until(s=>s.replay<0,5000); check('and left',s.replay<0);
await travel('Snow village'); s=await until(s=>s.region==='Frost Peak',6000); check('the map leads to the snow village',s.region==='Frost Peak',s.region); await wait(600); await shot('w-snow');
await g.evaluate(()=>{Module.ccall('fr_scene',null,['string'],['spot 531.0 0.2 37.6 3.1416 -0.25']); Module._fr_unfreeze();}); await wait(800); await key('e'); s=await until(s=>s.snowState===1,8000); check('the snow gun sets the snow off',s.snowState===1,s.message); a=s;
q=await until(q=>q.loops.Rumble>0.05,60000,so); check('it rumbles',q.loops.Rumble>0.05,q.loops);
s=await until(s=>s.snowVillage>0.8,200000); check('it reaches the village',s.snowVillage>0.8,s.snowVillage); await shot('w-avalanche');
s=await until(s=>s.snowState===2,300000); check('and comes to rest',s.snowState===2,s.message,s.gone); await shot('w-buried');
await g.evaluate(()=>{Module.ccall('fr_scene',null,['string'],['Ski lift']); Module._fr_unfreeze();}); await wait(600); check('rebuilding clears the village',(await st()).snowState===0&&(await st()).snowVillage===0);
s=await travel('Top of Frost Peak'); check('the top of the mountain',s.region==='Frost Peak',s.region); await wait(600); await shot('w-top');
await b.close(); console.log(bad?bad+' failed':'all passed'); process.exit(bad?1:0);
