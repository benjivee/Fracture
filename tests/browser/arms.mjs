// Uses every new tool with real keys, and looks at the result.
import {open,ready} from './lib.mjs'; const part=process.argv[2];
const wait=ms=>new Promise(r=>setTimeout(r,ms)); let bad=0;
const {b,g}=await open(undefined,1366,part=='shots'?768:620); g.removeAllListeners('console'); await ready(g);
await g.evaluate(()=>{localStorage.clear(); localStorage.setItem('fracture-settings','render_scale '+(innerHeight>700?'0.8':'0.4')+'\nauto_scale 0\n');}); await g.reload(); await ready(g); await g.click('#go'); await wait(800);
const st=async()=>JSON.parse(await g.evaluate(()=>Module.ccall('fr_state','string',[],[])));
const ok=(v,what,more='')=>{console.log(v?'ok  ':'FAIL',what,more); if(!v) bad++;};
const key=async(k,d=250,w=600)=>{await g.keyboard.press(k,{delay:d}); await wait(w);};
const until=async(f,ms=40000)=>{const t=Date.now(); let c; do{c=await st(); if(f(c)) return c; await wait(250);}while(Date.now()-t<ms); return c;};
const turn=async(yaw,pitch)=>{for(let i=0;i<60;i++){const c=await st(); const dy=Math.atan2(Math.sin(yaw-c.yaw),Math.cos(yaw-c.yaw)),dp=pitch-c.pitch; if(Math.abs(dy)<.02&&Math.abs(dp)<.02) return; await g.evaluate((x,y)=>Module._fr_look(x,y),-dy/.0021,-dp/.0021); await wait(250);}};
const goto=async n=>{await g.evaluate(n=>{Module.ccall('fr_scene',null,['string'],[n]); Module._fr_unfreeze();},n); await wait(1200);};
const tool=async(set,i)=>{let c; for(let k=0;k<8;k++){await key(String(set),200,350); c=await st(); if(c.tool==i) return true;} return false;};
const hold=async(k,ms)=>{await g.keyboard.down(k); await wait(ms); await g.keyboard.up(k); await wait(300);};
const shot=async n=>g.screenshot({path:n+'.png'});
if(part=='1'){
 await key('q'); let c=await st(); ok(c.picker,'Q opens the picker'); await shot('a0'); await key('q');
 await goto('Workshop'); c=await until(c=>c.near=='Workshop'); ok(c.near=='Workshop','at the workshop'); await turn(c.yaw,-.02);
 for(const [i,n] of [[12,'scattergun'],[13,'rifle'],[15,'cannon']]){ ok(await tool(3,i),'3 reaches the '+n); await key('f',150,900); await key('f'); }
 ok(await tool(3,14),'3 reaches the rotary gun'); await g.keyboard.down('f'); await wait(2500); await shot('a1'); await g.keyboard.up('f');
 c=await until(c=>c.whole<c.planned,20000); ok(c.whole<c.planned,'the guns broke something',c.whole+'/'+c.planned);
 ok(await tool(4,17),'4 reaches the rocket launcher'); const w=c.whole; await turn(c.yaw+.22,-.02); await key('f',150,300); await shot('a2'); c=await until(c=>c.whole<w-5,30000); ok(c.whole<w-5,'a rocket blows a hole',c.whole);
 ok(await tool(4,16),'4 reaches the grenades'); await key('f',150,100); c=await st(); ok(c.busy>=1,'a grenade is ticking'); c=await until(c=>c.busy==0,60000); ok(c.busy==0,'and goes off');
 ok(await tool(4,23),'4 reaches the pipe bombs'); await shot('a7'); const w2=(await st()).whole; await key('f',150,50); c=await until(c=>c.busy>=1,3000); ok(c.busy>=1,'a pipe bomb flies'); c=await until(c=>c.busy==0,15000); ok(c.busy==0,'and goes off when it hits'); await wait(1500); c=await st(); ok(c.whole<w2,'and breaks the wall',w2-c.whole);
}
if(part=='2'){
 await goto('Park'); let c=await st(); console.log('    looks at',c.aim,c.near); await shot('a3'); await turn(Math.PI,-.10); await g.keyboard.down('w'); await until(c=>c.z>59.5,15000); await g.keyboard.up('w');
 ok(await tool(5,21),'5 reaches the flamethrower'); await turn(Math.PI+.25,-.08); await g.keyboard.down('f'); c=await until(c=>c.burning>2,40000); await shot('a4'); await g.keyboard.up('f'); ok(c.burning>2,'the barn burns',c.burning);
 await g.keyboard.down('s'); await wait(2500); await g.keyboard.up('s'); c=await until(c=>c.burning>25,90000); await shot('a5'); ok(c.burning>25,'the fire spreads',c.burning);
 c=await until(c=>c.near=='Timber barn'&&c.whole<30||c.burning==0,120000); await shot('a6'); console.log('    ',c.near,c.whole,c.burning,'physics',c.physMs.toFixed(1));
}
if(part=='3'){
 await goto('Water tower'); let c=await st(); await shot('a7'); ok(await tool(1,8),'1 reaches the winch'); const y=Math.atan2(-(53.4-c.x),-(-18.4-c.z)); await turn(y,-.02); await key('f'); c=await st(); console.log('    ',c.aim,c.message); await turn(y,-.6); await key('f'); c=await st(); ok(c.cables==1,'a cable is stretched',c.message);
 await turn(y,.05); await shot('a8'); await key('r'); c=await st(); ok(c.reeling==1,'R reels it in',c.message); c=await until(c=>c.near=='Water tower'&&c.whole<c.planned,60000); ok(c.whole<c.planned,'the leg comes off',c.whole+'/'+c.planned); await wait(3000); await shot('a9'); await key('x'); c=await st(); ok(c.cables==0,'X takes the cables away');
 ok(await tool(1,9),'1 reaches the booster'); await key('f'); c=await st(); console.log('    ',c.boosters,c.message);
 await goto('Workshop'); c=await st(); await turn(c.yaw,-.02); ok(await tool(4,20),'4 reaches the air strike'); await key('f'); c=await st(); ok(c.busy>=8,'eight bombs are coming',c.busy); await g.keyboard.down('s'); await wait(1800); await g.keyboard.up('s'); await until(c=>c.busy<6,30000); await shot('b0'); c=await until(c=>c.busy==0,60000); await wait(1500); await shot('b1'); c=await st(); ok(c.near!='Workshop'||c.whole<90,'they hit',c.near+' '+c.whole);
 ok(await tool(2,11),'2 reaches the laser'); await g.keyboard.down('f'); await wait(1200); await shot('b2'); await g.keyboard.up('f');
}
if(part=='shots'){
 await goto('Workshop'); const n=['scatter','rifle','rotary','cannon']; for(const [s,i,k] of [[3,12],[3,13],[3,14],[3,15],[4,16],[4,17],[4,18],[4,19],[4,20],[1,8],[1,9],[2,10],[2,11],[5,21],[5,22]]){ await tool(s,i); await wait(300); await g.screenshot({path:'h'+i+'.png',clip:{x:683,y:384,width:683,height:384}}); }
}
console.log(part,bad,'failed'); await b.close(); process.exit(bad?1:0);
