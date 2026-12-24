// Every district machine and new tool, with real key presses.
import {open,ready} from './lib.mjs'; const wait=ms=>new Promise(r=>setTimeout(r,ms));
const {b,g}=await open('http://localhost:8123/game',900,520); await ready(g); await g.mouse.click(400,200); await wait(500);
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
await go('Warehouse'); await walk(-17.1,49.8); s=await at(-17.1,1.22,49.7); await press('e'); s=await until(s=>/opening/.test(s.message)); check('E on the button opens the warehouse door',/opening/.test(s.message),s.aim,s.message);
await wait(9000); await g.screenshot({path:'d0.png'});
await go('Wrecking crane'); await walk(57,47.4); await at(57,1.22,47.3); await press('e'); s=await st(); check('E starts the crane',/Crane/.test(s.message),s.aim,s.message);
await aim(-2.3,0.05); s=await until(s=>s.near==='Old gatehouse'&&s.whole<s.planned-3,60000); check('the ball breaks the gatehouse',s.whole<s.planned-3,s.whole,s.planned); await g.screenshot({path:'d1.png'});
await go('Factory'); await tool(1); await at(50.5,0.5,13.2); await press('f'); s=await until(s=>s.byGun,8000); check('gravity gun pulls a drum in',s.byGun,s.aim); await wait(2500); await g.screenshot({path:'d2.png'});
await at(57,3,4); await press('f'); s=await st(); check('F launches it',!s.byGun); s=await until(s=>s.near==='Factory'&&s.whole<s.planned,25000); check('the fuel drum hurts the factory',s.whole<s.planned,s.near,s.whole,s.planned); await wait(4000); await g.screenshot({path:'d3.png'});
const hurt=(await until(s=>s.near==='Factory')).whole;
await tool(5); await at(53.5,0.3,8.6); await g.keyboard.down('f'); await wait(2500); await g.screenshot({path:'d4.png'}); s=await until(s=>s.near==='Factory'&&s.whole===s.planned,120000); await g.keyboard.up('f'); check('repair gun rebuilds it',s.whole===s.planned,hurt,s.whole,s.planned); await wait(3000); s=await st(); check('and it still stands afterwards',s.whole===s.planned,s.whole,s.load);
await tool(6); await at(57,4,4); await wait(1200); await g.screenshot({path:'d5.png'});
await go('Water tower'); await tool(7); const n0=(await st()).standing; await aim((await st()).yaw+1.2,-0.35); await wait(600); await g.screenshot({path:'d6.png'}); await press('f'); s=await st(); check('builder places a column with its footing',s.standing===n0+2,s.standing-n0,s.message,s.near);
await press('f'); s=await st(); check('a second one stands against the first',s.standing>n0+2,s.standing-n0,s.message);
await press(']'); await press('r'); await press('ArrowUp',150); await wait(500); await g.screenshot({path:'d7.png'}); await press('f'); s=await st(); check('and a beam on the column',s.standing>n0+3,s.standing-n0,s.message);
await press('Tab'); await wait(400); await g.screenshot({path:'d8.png'}); await press('Tab');
await b.close(); console.log(bad,'failed');
