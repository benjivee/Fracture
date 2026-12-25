// Gets into vehicles and drives them through things with real keys.
import {open,ready} from './lib.mjs'; const part=process.argv[2]||'1';
const wait=ms=>new Promise(r=>setTimeout(r,ms)); let bad=0;
const {b,g}=await open(undefined,1366,part=='shots'?768:620); g.removeAllListeners('console'); await ready(g);
await g.evaluate(q=>{localStorage.clear(); localStorage.setItem('fracture-settings','render_scale '+q+'\nauto_scale 0\n');},part=='shots'?'0.8':'0.4'); await g.reload(); await ready(g); await g.click('#go'); await wait(800);
const st=async()=>JSON.parse(await g.evaluate(()=>Module.ccall('fr_state','string',[],[])));
const ok=(v,what,more='')=>{console.log(v?'ok  ':'FAIL',what,more); if(!v) bad++;};
const key=async(k,d=250,w=600)=>{await g.keyboard.press(k,{delay:d}); await wait(w);};
const until=async(f,ms=40000)=>{const t=Date.now(); let c; do{c=await st(); if(f(c)) return c; await wait(200);}while(Date.now()-t<ms); return c;};
const turn=async(yaw,pitch)=>{for(let i=0;i<60;i++){const c=await st(); const dy=Math.atan2(Math.sin(yaw-c.yaw),Math.cos(yaw-c.yaw)),dp=pitch-c.pitch; if(Math.abs(dy)<.02&&Math.abs(dp)<.02) return; await g.evaluate((x,y)=>Module._fr_look(x,y),-dy/.0021,-dp/.0021); await wait(250);}};
const at=async(x,y,z)=>{const c=await st(),dx=x-c.x,dz=z-c.z; await turn(Math.atan2(-dx,-dz),Math.atan2(y-c.y-1.62,Math.hypot(dx,dz)));};
const goto=async n=>{await g.evaluate(n=>{Module.ccall('fr_scene',null,['string'],[n]); Module._fr_unfreeze();},n); await wait(1200);};
const walk=async(x,z,near)=>{await at(x,1.4,z); await g.keyboard.down('w'); await until(c=>Math.hypot(c.x-x,c.z-z)<near,15000); await g.keyboard.up('w'); await wait(500);};
const shot=async n=>g.screenshot({path:n+'.png'});
let c;
if(part=='1'){
 await goto('City gate'); await wait(2500); c=await st(); ok(c.vehicles>=4,'vehicles wait at the gate',c.vehicles); await shot('v0');
 await walk(112.6,32,2.2); await at(114.5,.9,29.6); await shot('v1'); await key('e'); c=await st(); ok(c.driving=='Racer','E gets in',c.driving+' '+c.aim); await shot('v2');
 await g.keyboard.down('w'); await g.keyboard.down('d'); await wait(900); await g.keyboard.up('d'); await g.keyboard.down('a'); await wait(700); await g.keyboard.up('a'); c=await until(c=>c.speed>9,20000); await shot('v3'); await g.keyboard.up('w'); ok(c.speed>9,'W drives',c.speed.toFixed(1));
 await g.keyboard.down('Space'); c=await until(c=>Math.abs(c.speed)<.5,30000); await g.keyboard.up('Space'); ok(Math.abs(c.speed)<.5,'Space brakes',c.speed.toFixed(1)+' at '+c.x.toFixed(0)+' '+c.z.toFixed(0)+' condition '+c.condition);
 await key('c'); await wait(900); await shot('v4'); await key('c'); await wait(900); await shot('v4b'); await key('c'); const x=c.x; await key('e'); c=await st(); ok(c.driving==''&&c.y<2.2&&Math.hypot(c.x-x)<6,'E gets out beside it, or onto the roof when hemmed in',[c.x,c.y,c.z].map(v=>v.toFixed(1)).join(' ')); await shot('v5');
 const p=await st(); await g.keyboard.down('w'); await wait(1500); await g.keyboard.up('w'); c=await st(); ok(Math.hypot(c.x-p.x,c.z-p.z)>.7,'and walks on');
}
if(part=='2'){
 await goto('Workshop'); await wait(800); await key('q'); await wait(600); await shot('w0'); c=await st(); const had=c.vehicles; ok(c.picker,'the picker is open');
 await g.mouse.move(Number(process.argv[3]||1090),Number(process.argv[4]||285),{steps:3}); await wait(500); await g.mouse.down(); await wait(300); await g.mouse.up(); await wait(1500); c=await st(); ok(c.vehicles==had+1&&!c.menu,'the picker brings a vehicle',c.message); await shot('w1');
 c=await until(c=>c.driving!='',5000); ok(c.driving!='','and puts the player in it',c.driving+' yaw '+c.yaw.toFixed(2)); await shot('w2');
 const w=(await st()).whole; await turn((await st()).yaw,-.1); await g.keyboard.down('w'); c=await until(c=>c.near=='Workshop'&&c.whole<c.planned-8,60000); await shot('w3'); ok(c.whole<c.planned-3,'driving into the workshop breaks it',c.whole+'/'+c.planned+' condition '+c.condition.toFixed(2)); await wait(6000); await shot('w4'); await g.keyboard.up('w');
}
if(part=='3'){
 await goto('City gate'); await wait(2000); await walk(114,33,1.5); await at(114.8,1.4,35); await key('e'); c=await st(); ok(c.driving=='Rocket truck','into the rocket truck',c.driving); await shot('x0');
 await turn(-1.5,.02); await key('f',200,300); c=await st(); ok(c.busy>=1,'F fires a rocket',c.busy); await shot('x1'); await until(c=>c.busy==0,20000); await key('e'); c=await st(); ok(c.driving=='','out again');
}
if(part=='shots'){ await goto('City gate'); await wait(2500); await shot('y0'); }
console.log(part,bad,'failed'); await b.close(); process.exit(bad?1:0);
