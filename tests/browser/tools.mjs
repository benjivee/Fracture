import {open,ready} from './lib.mjs';
const wait=ms=>new Promise(r=>setTimeout(r,ms)); let bad=0;
const ok=(n,c,x='')=>{ if(!c) bad++; console.log(c?'PASS':'FAIL',n,x); };
const {b,g}=await open('http://localhost:8123/frame',480,300);
await wait(500); const f=g.frames().find(f=>f.url().endsWith('/game')); await ready(f);
const st=async()=>JSON.parse(await f.evaluate(()=>Module.ccall('fr_state','string',[],[])));
const press=async(k,ms=120)=>{ await g.keyboard.down(k); await wait(ms); await g.keyboard.up(k); await wait(200); };
const setKey=[1,1,2,4,2,6,6,6];  // the number key of each tool's set; pressing it again takes the next tool
const tool=async n=>{ for(let i=0;i<7&&(await st()).tool!==n;i++) await press(String(setKey[n])); };
const until=async(c,ms)=>{ for(let t=0;t<ms;t+=300){ if(c(await st())) return true; await wait(300);} return false; };
await (await f.$('#go')).click(); await wait(500);
const yard=async()=>{ await f.evaluate(()=>{Module.ccall('fr_scene',null,['string'],['yard']);Module.ccall('fr_unfreeze',null,[],[]);}); await wait(600); }; await yard(); const all=(await st()).standing;
let a=await st(); ok('building stands at the start',a.standing===all&&a.tool===2,JSON.stringify([a.standing,a.load,a.tool]));
await g.keyboard.down('w'); await until(s=>s.x<-7.9,15000); await g.keyboard.up('w'); await wait(500);
let c=await st(); console.log('aims at',c.aim,c.far); for(let i=0;i<20&&!((await st()).aim==='Brickwork'&&(await st()).far<3.4);i++) await press('ArrowDown',60); c=await st(); console.log('aims at',c.aim,c.far);
await g.screenshot({path:'t0.png'}); for(let i=0;i<8&&(await st()).standing===all;i++){ await press('f'); await wait(900); }
c=await st(); ok('hammer breaks a part',c.standing!==all,c.standing); a=c;
await press('4'); ok('4 = charges',(await st()).tool===3);
await press('f'); await press('ArrowDown',100); await press('f'); c=await st(); console.log('aims at',c.aim,c.far); ok('F places charges',c.charges===2,c.charges);
await press('r'); await until(s=>s.standing<a.standing-20,6000); c=await st(); ok('R blows them up',c.charges===0&&c.standing<a.standing-20,JSON.stringify([c.charges,c.standing,c.moving]));
await wait(1500); await g.screenshot({path:'t1.png'});
await press('g',2500); await wait(800); c=await st(); ok('G rebuilds the building',c.standing===all&&c.charges===0,JSON.stringify([c.standing,c.load]));
await yard(); await tool(4); ok('cutter',(await st()).tool===4);
await g.keyboard.down('w'); await until(s=>s.x<-7.4,15000); await g.keyboard.up('w'); await wait(300);
await g.keyboard.down('f'); await until(s=>s.standing!==all,6000); await g.keyboard.up('f'); c=await st(); ok('holding F cuts',c.standing!==all,c.standing);
await tool(5); ok('repair gun',(await st()).tool===5);
await press('c'); await tool(6); await wait(500); await g.screenshot({path:'t2.png'});
await press('Tab'); await wait(500); await g.screenshot({path:'t3.png'});
console.log(bad,'failed'); await b.close();
