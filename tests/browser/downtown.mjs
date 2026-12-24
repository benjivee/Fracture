// Downtown: the new places are in the menu's list, a fire truck drives off, a public building comes down by hand and is rebuilt, and the tallest tower falls.
import {open,ready} from './lib.mjs'; const wait=ms=>new Promise(r=>setTimeout(r,ms));
const {b,g}=await open('http://localhost:8123/game',900,520); await ready(g); await g.evaluate(()=>localStorage.setItem('fracture-settings','render_scale 0.4\nauto_scale 0\n')); await g.reload(); await ready(g); await g.mouse.click(400,200); await wait(500);
let bad=0; const check=(n,ok,...v)=>{ if(!ok) bad++; console.log(ok?'PASS':'FAIL',n,JSON.stringify(v)); };
const st=async()=>JSON.parse(await g.evaluate(()=>Module.ccall('fr_state','string',[],[])));
const press=async(k,ms=120)=>{ await g.keyboard.press(k,{delay:ms}); await wait(250); };
const until=async(f,ms=20000)=>{ const t=Date.now(); let s; do { s=await st(); if(f(s)) return s; await wait(150);} while(Date.now()-t<ms); return s; };
const go=async(n,run=true)=>{ await g.evaluate((n,run)=>{Module.ccall('fr_scene',null,['string'],[n]);if(run)Module.ccall('fr_unfreeze',null,[],[]);},n,run); await wait(600); };
const aim=async(yaw,pitch)=>{ for(let i=0;i<60;i++){ const s=await st(); const dy=Math.atan2(Math.sin(yaw-s.yaw),Math.cos(yaw-s.yaw)), dp=pitch-s.pitch; if(Math.abs(dy)<0.02&&Math.abs(dp)<0.02) return s;
  await g.evaluate((x,y)=>Module.ccall('fr_look',null,['number','number'],[x,y]),-dy/0.0021,-dp/0.0021); await wait(180);} return await st(); };
const at=async(x,y,z)=>{ const s=await st(); const dx=x-s.x,dz=z-s.z,h=Math.hypot(dx,dz); return aim(Math.atan2(-dx,-dz),Math.atan2(y-(s.y+1.62),h)); };
let s; const seen=[];
for(const n of ['Meridian tower','Twin towers','Crown building','Hospital','School','Police station','Fire station','Stadium','Train station','Shopping mall']){ await go(n); s=await st(); seen.push([n,s.near,s.whole===s.planned]); }
check('ten places downtown can be visited and stand whole',seen.every(x=>x[2]),seen);
await go('Police station'); await press('4'); for(let i=0;i<7&&(await st()).tool!==3;i++) await press('4');
const p=await st(); console.log('at',p.x,p.z,p.tool);
await at(291.5,1.4,43); await g.keyboard.down('w'); await until(s=>/Column|Wall|Panel|Window|Glass|Plinth/i.test(JSON.stringify(s.aim))&&false,3500); await g.keyboard.up('w'); s=await st(); console.log('now at',s.x,s.z,JSON.stringify(s.aim));
await g.screenshot({path:'d0.png'});
const face=s.yaw; for(const [dy,p] of [[0.30,-0.30],[0.15,-0.32],[0,-0.32],[-0.15,-0.32],[-0.42,-0.05],[-0.42,-0.30]]){ await aim(face+dy,p); await press('f'); } s=await st(); check('charges stick to the police station',s.charges>=3,s.charges,s.near);
await g.keyboard.down('s'); await wait(3000); await g.keyboard.up('s'); await press('r'); await wait(1500); await g.keyboard.down('w'); await until(s=>s.near==='Police station',8000); await g.keyboard.up('w'); s=await until(s=>s.near==='Police station'&&s.whole<s.planned-15,9000); check('and tear a hole in it',s.whole<s.planned-15,s.near,s.whole,s.planned); await g.screenshot({path:'d1.png'});
await g.keyboard.down('g'); s=await until(s=>s.whole===s.planned&&s.moving<80,25000); await g.keyboard.up('g'); check('holding G rebuilds it',s.whole===s.planned,s.whole,s.planned);
await go('Fire station'); await at(320.5,1.6,34.9); await g.keyboard.down('w'); await until(s=>Math.hypot(s.x-321,s.z-34.9)<2.6,8000); await g.keyboard.up('w'); await press('e'); s=await until(s=>s.driving,3000); check('E gets into a parked fire truck',s.driving==='Fire truck',s.driving,s.aim,s.x,s.z);
await g.keyboard.down('w'); s=await until(s=>Math.abs(s.speed)>3,20000); await g.screenshot({path:'d3.png'}); await g.keyboard.up('w'); check('and it drives',Math.abs(s.speed)>3,s.speed); await press('e');
await go('tower down 26',false); s=await st(); await g.screenshot({path:'d2.png'}); check('the tallest tower falls',s.moving>300,s.moving);
await go('City gate'); s=await until(s=>s.moving<60,15000); check('and the city is whole again after a reset',s.moving<60,s.moving);
console.log(bad,'failed'); await b.close(); process.exit(bad?1:0);
