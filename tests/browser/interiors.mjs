// Inside the buildings with real key presses: the door, the stairs, charges planted upstairs, a lift.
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
const spot=v=>go('spot '+v);
const X=128,Z=-7,W=(x,z,n=0.5)=>walk(X+x,Z-z,n);
await spot('128 0.2 4 0 0'); s=await st(); const all=s.standing;
s=await W(0,-4.4,0.6); check('walks in through the front door of the Bank',Math.abs(s.z-Z)<5.5,s.z); await g.screenshot({path:'i0.png'});
await spot('121.7 0.2 -9.9 0 0'); await W(-6.3,5.2,0.35); s=await W(-2.4,5.2,0.35); check('climbs the stairs to the next floor',s.y>3.1,s.y); await wait(300); await g.screenshot({path:'i1.png'});
s=await W(-2.4,2.9,0.5); check('and walks on up there',s.y>3.1,s.y);
await g.keyboard.press('4'); await wait(300); await at(X-2.2,s.y+1.2,Z-2.2);
for(const [x,z] of [[-2.2,-2.2],[2.2,-2.2],[-2.2,2.2],[2.2,2.2]]){ s=await at(X+x,s.y+0.9,Z-z); await g.keyboard.press('f',{delay:200}); await wait(400); }
s=await st(); check('F plants charges inside',s.charges>=2,s.charges,s.aim,s.far); const n=s.charges; await g.screenshot({path:'i2.png'});
await g.keyboard.press('r',{delay:200}); s=await until(s=>s.charges===0&&s.standing<all-20,st,20000); check('R blows the building up from inside',s.standing<all-20,all-s.standing); await wait(1500); await g.screenshot({path:'i3.png'});
await spot('310 0.4 12.2 3.14 0.05'); s=await until(s=>s.aim==='Lift door'||s.aim==='Lift',st,4000); check('a lift in Meridian tower',/^Lift/.test(s.aim),s.aim); const y0=s.y;
await g.keyboard.press('e',{delay:200}); s=await until(s=>s.y>y0+10,st,8000); check('E rides it up',s.y>y0+10,s.y); await wait(1500); s=await st(); check('onto a floor that carries',s.y>y0+10,s.y); await g.screenshot({path:'i4.png'});
const button=async(h,name)=>{ const f=(await st()).y; await at(310.76,f+h,15.29); let s=await until(s=>s.aim===name,st,4000); check('the '+name+' button',s.aim===name,s.aim,s.message); await g.keyboard.press('e',{delay:200}); await until(s=>Math.abs(s.y-f)>4,st,8000); await wait(1500); s=await st(); return s.y-f; };
let d=await button(1.42,'Lift up'); check('goes up one floor',d>6&&d<6.8,d); d=await button(1.14,'Lift down'); check('and the other one down again',d<-6&&d>-6.8,d); await g.screenshot({path:'i5.png'});
await b.close(); console.log(bad?bad+' failed':'all passed'); process.exit(bad?1:0);
