// Harbor Bay and Green Valley with real key presses: names, the sea, a boat, swimming, a golden gear.
import {open,ready} from './lib.mjs'; const wait=ms=>new Promise(r=>setTimeout(r,ms));
const {b,g}=await open(undefined,900,520); let bad=0;
await ready(g); await g.evaluate(()=>localStorage.setItem('fracture-settings','render_scale 0.4\nauto_scale 0\n')); await g.reload(); await ready(g); await g.mouse.click(400,200); await wait(500);
const st=async()=>JSON.parse(await g.evaluate(()=>Module.ccall('fr_state','string',[],[]))), so=async()=>JSON.parse(await g.evaluate(()=>FractureSound.state()));
const check=(n,ok,...x)=>{ console.log(ok?'ok  ':'FAIL',n,...x.map(v=>typeof v==='string'?v:JSON.stringify(v))); if(!ok) bad++; };
const until=async(f,get=st,ms=25000)=>{ const t=Date.now(); let s; do { s=await get(); if(f(s)) return s; await wait(150);} while(Date.now()-t<ms); return s; };
const go=async n=>{ await g.evaluate(n=>{Module.ccall('fr_scene',null,['string'],[n]); Module._fr_unfreeze();},n); await wait(600); };
const aim=async(yaw,pitch)=>{ for(let i=0;i<60;i++){ const s=await st(); const dy=Math.atan2(Math.sin(yaw-s.yaw),Math.cos(yaw-s.yaw)), dp=pitch-s.pitch; if(Math.abs(dy)<0.02&&Math.abs(dp)<0.02) return s;
  await g.evaluate((x,y)=>Module.ccall('fr_look',null,['number','number'],[x,y]),-dy/0.0021,-dp/0.0021); await wait(150);} return await st(); };
const at=async(x,y,z)=>{ const s=await st(); const dx=x-s.x,dz=z-s.z; return aim(Math.atan2(-dx,-dz),Math.atan2(y-(s.y+1.62),Math.hypot(dx,dz))); };
const walk=async(x,z,near=1)=>{ await at(x,1.4,z); await g.keyboard.down('w'); const s=await until(s=>Math.hypot(s.x-x,s.z-z)<near,st,20000); await g.keyboard.up('w'); await wait(300); return s; };
let s,q;
await go('Green Valley'); s=await st(); check('Green Valley has its name',s.region==='Green Valley',s.region); await g.screenshot({path:'g0.png'});
await go('Fishing pier'); s=await st(); check('and Harbor Bay',s.region==='Harbor Bay',s.region);
q=await until(s=>s.loops.Waves>0.1,so); check('waves can be heard',q.loops.Waves>0.1,q.loops);
await walk(150.3,171,0.8); s=await at(153.3,-0.5,171.5); await g.screenshot({path:'g5.png'}); await g.keyboard.press('e',{delay:200}); s=await until(s=>s.driving==='Boat',st,6000); check('E on a boat takes the wheel',s.driving==='Boat',s.aim,s.message);
await g.keyboard.down('w'); s=await until(s=>s.speed>5,st,20000); await g.screenshot({path:'g1.png'}); check('W drives it over the water',s.speed>5,s.speed,s.y); await g.keyboard.up('w');
await until(s=>Math.abs(s.speed)<1,st,20000); await g.keyboard.press('e',{delay:200}); s=await until(s=>s.driving===''&&s.swimming,st,15000);
if(!s.swimming){ await g.keyboard.down('d'); s=await until(s=>s.swimming,st,15000); await g.keyboard.up('d'); }
check('off the boat the player swims',s.swimming===1||s.swimming===true,s.y); await wait(1500); await g.screenshot({path:'g2.png'});
q=await until(s=>s.heard.Splash>0,so,5000); check('splash',q.heard.Splash>0);
await g.keyboard.down('v'); s=await until(s=>s.y<-5,st,20000); await g.screenshot({path:'g3.png'}); await g.keyboard.up('v'); check('V dives',s.y<-5,s.y);
await go('Lighthouse'); const m=(await st()).money; s=await walk(338.5,250,0.7); s=await until(s=>s.gears===1,st,4000); check('a golden gear by the lighthouse, with money',s.gears===1&&s.money===m+150,s.gears,s.money); await g.screenshot({path:'g4.png'});
await g.reload(); await ready(g); await g.mouse.click(400,200); await wait(600); s=await st(); check('it is kept',s.gears===1,s.gears);
await b.close(); console.log(bad?bad+' failed':'all passed'); process.exit(bad?1:0);
