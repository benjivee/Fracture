// The city: the way in, the stairs, a tower, a car, the petrol pumps and the repair gun, with real key presses.
import {open,ready} from './lib.mjs'; const wait=ms=>new Promise(r=>setTimeout(r,ms));
const {b,g}=await open('http://localhost:8123/game',900,520); await ready(g); await g.evaluate(()=>localStorage.setItem('fracture-settings','render_scale 0.4\nauto_scale 0\n')); await g.reload(); await ready(g); await g.mouse.click(400,200); await wait(500);
let bad=0; const check=(n,ok,...v)=>{ if(!ok) bad++; console.log(ok?'PASS':'FAIL',n,JSON.stringify(v)); };
const st=async()=>JSON.parse(await g.evaluate(()=>Module.ccall('fr_state','string',[],[])));
const press=async(k,ms=120)=>{ await g.keyboard.press(k,{delay:ms}); await wait(250); };
const until=async(f,ms=20000)=>{ const t=Date.now(); let s; do { s=await st(); if(f(s)) return s; await wait(150);} while(Date.now()-t<ms); return s; };
const go=async n=>{ await g.evaluate(n=>{Module.ccall('fr_scene',null,['string'],[n]);Module.ccall('fr_unfreeze',null,[],[]);},n); await wait(600); };
const aim=async(yaw,pitch)=>{ for(let i=0;i<60;i++){ const s=await st(); const dy=Math.atan2(Math.sin(yaw-s.yaw),Math.cos(yaw-s.yaw)), dp=pitch-s.pitch; if(Math.abs(dy)<0.02&&Math.abs(dp)<0.02) return s;
  await g.evaluate((x,y)=>Module.ccall('fr_look',null,['number','number'],[x,y]),-dy/0.0021,-dp/0.0021); await wait(180);} return await st(); };
const at=async(x,y,z)=>{ const s=await st(); const dx=x-s.x,dz=z-s.z,h=Math.hypot(dx,dz); return aim(Math.atan2(-dx,-dz),Math.atan2(y-(s.y+1.62),h)); };
const walk=async(x,z,near=1.6)=>{ await at(x,1.4,z); await g.keyboard.down('w'); await until(s=>Math.hypot(s.x-x,s.z-z)<near,15000); await g.keyboard.up('w'); await wait(500); };
const setKey=[1,1,2,4,2,6,6,6];  // the number key of each tool's set; pressing it again takes the next tool
const tool=async n=>{ for(let i=0;i<7&&(await st()).tool!==n;i++) await press(String(setKey[n])); };
let s;
await go('City gate'); let a=await st(); await g.keyboard.down('s'); s=await until(s=>s.x<91,12000); await g.keyboard.up('s'); check('the gate joins the district and the city',a.x>99&&s.x<92,a.x,s.x);
await go('Footbridge'); await walk(188,36.9,0.7); await at(178,3,37.0); await g.keyboard.down('w'); s=await until(s=>s.y>4.8,15000); await g.keyboard.up('w'); check('the stairs lead up to the footbridge',s.y>4.8,s.x,s.y,s.z); await g.screenshot({path:'c0.png'});
await go('Skyline tower'); await walk(197,38,1.2); await walk(197,20,1.5); await tool(3); for(const x of [199,196.5,194.5]) for(const y of [0.8,1.8]) { await at(x,y,15.4); await press('f'); } s=await st(); check('charges stick to the tower',s.charges>=4,s.charges,s.aim);
await g.keyboard.down('s'); await wait(3500); await g.keyboard.up('s'); await at(196,14,8); await press('r'); await wait(2500); await g.screenshot({path:'c1.png'}); s=await until(s=>s.near==='Skyline tower'&&s.whole<s.planned-60,9000); check('and bring part of it down',s.whole<s.planned-60,s.near,s.whole,s.planned,'load',s.load); s=await until(s=>s.moving<60,45000); console.log('later',s.whole,'of',s.planned,'moving',s.moving); await g.screenshot({path:'c2.png'});
await go('City square'); await walk(134,38.6,1.2); await tool(1); await at(134,0.9,34.9); await press('f'); s=await until(s=>s.byGun,8000); check('the gravity gun lifts a car',s.byGun,s.aim); await wait(2500); await g.screenshot({path:'c3.png'}); await press('f'); await wait(1500);
await go('Petrol station'); await walk(259.8,-31.6,2.2); await tool(3); await at(259.8,0.8,-34.8); await press('f'); await g.keyboard.down('s'); await wait(2500); await g.keyboard.up('s'); await press('r'); await wait(1200); await g.screenshot({path:'c4.png'}); await at(262,1.5,-43); s=await until(s=>s.near==='Petrol station'&&s.whole<s.planned-8,9000); check('the pumps go up',s.whole<s.planned-8,s.near,s.whole,s.planned);
await wait(6000); await walk(260,-33,1.5); await tool(5); await at(262,1,-36); s=await st(); const w0=s.whole; await g.keyboard.down('f'); s=await until(s=>s.near==='Petrol station'&&s.whole===s.planned,30000); await g.keyboard.up('f'); await g.screenshot({path:'c5.png'}); check('the repair gun builds the petrol station up again',s.whole===s.planned,s.near,w0,s.whole,s.planned);
await press('Tab'); await wait(500); s=await st(); check('Tab opens the menu',s.menu===1); await press('Tab');
console.log(bad,'failed'); await b.close();
