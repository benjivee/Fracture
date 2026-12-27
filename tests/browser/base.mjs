// The Military Base with real keys: pictures of it, a flight that ends with a nuclear bomb, the tank, the helicopter and the crane.
import {open,ready,press} from './lib.mjs'; const part=process.argv[2]||'pics';
const wait=ms=>new Promise(r=>setTimeout(r,ms)); let bad=0;
const {b,g}=await open(undefined,1366,part=='pics'?768:620); g.removeAllListeners('console'); await ready(g);
await g.evaluate(q=>{localStorage.clear(); localStorage.setItem('fracture-settings','render_scale '+q+'\nauto_scale 0\n');},part=='pics'?'0.7':'0.4'); await g.reload(); await ready(g); await g.click('#go'); await wait(800);
const st=async()=>JSON.parse(await g.evaluate(()=>Module.ccall('fr_state','string',[],[])));
const ok=(v,what,more='')=>{console.log(v?'ok  ':'FAIL',what,more); if(!v) bad++;};
const key=async(k,d=250,w=600)=>{await g.keyboard.press(k,{delay:d}); await wait(w);};
const until=async(f,ms=40000)=>{const t=Date.now(); let c; do{c=await st(); if(f(c)) return c; await wait(200);}while(Date.now()-t<ms); return c;};
const turn=async(yaw,pitch)=>{for(let i=0;i<60;i++){const c=await st(); const dy=Math.atan2(Math.sin(yaw-c.yaw),Math.cos(yaw-c.yaw)),dp=pitch-c.pitch; if(Math.abs(dy)<.03&&Math.abs(dp)<.03) return; await g.evaluate((x,y)=>Module._fr_look(x,y),-dy/.0021,-dp/.0021); await wait(250);}};
const at=async(x,y,z)=>{const c=await st(),dx=x-c.x,dz=z-c.z; await turn(Math.atan2(-dx,-dz),Math.atan2(y-c.y-1.62,Math.hypot(dx,dz)));};
const goto=async n=>{await g.evaluate(n=>{Module.ccall('fr_scene',null,['string'],[n]); Module._fr_unfreeze();},n); await wait(1200);};
const walk=async(x,z,near)=>{await at(x,1.4,z); await g.keyboard.down('w'); await until(c=>Math.hypot(c.x-x,c.z-z)<near,240000); await g.keyboard.up('w'); await wait(500);};
const shot=async n=>g.screenshot({path:'b-'+n+'.png'}); let c;
if(part=='pics') for(const n of ['Military base','Base runway','Hangar 1','Control tower','Secret bunker','Helicopters','Tanks','Headquarters']){ await goto(n); await wait(2200); await shot(n.replace(/ /g,'')); }
if(part=='bomber'){
 await goto('Base runway'); await wait(1500); await walk(-278,-478.5,3.2); await at(-278,2.2,-481); await key('e'); c=await st(); ok(c.driving=='Bomber','E gets into the bomber',c.driving+' '+c.message); await shot('fly0');
 await g.keyboard.down('w'); await wait(1500); await turn(-Math.PI/2,.12); c=await until(c=>c.flying,180000); ok(c.flying,'it takes off',c.speed.toFixed(0)); await turn(-Math.PI/2,.30); await shot('fly1'); c=await until(c=>c.height>75,180000); ok(c.height>75,'and climbs',c.height); await g.keyboard.up('w');
 // Steers for the Crown building and lets go when the bomb would fall about there.
 for(let k=0;k<200;k++){ c=await st(); const dx=362-c.x,dz=60-c.z,far=Math.hypot(dx,dz),fall=Math.sqrt(c.height/4.9)*c.speed; if(k==12) await shot('fly2'); if(far<fall+10) break; const yaw=Math.atan2(-dx,-dz),dy=Math.atan2(Math.sin(yaw-c.yaw),Math.cos(yaw-c.yaw)),want=c.height<70?.1:c.height>110?-.05:0; await g.evaluate((x,y)=>Module._fr_look(x,y),-Math.max(-.5,Math.min(.5,dy))/.0021,-(want-c.pitch)/.0021); await wait(200); } await shot('fly3'); await key('f',200,200); c=await st(); ok(c.nukes+c.clouds>0,'F drops the bomb',c.message); await shot('fly4');
 c=await until(c=>c.clouds>0,60000); ok(c.clouds>0,'it goes off'); await wait(500); await shot('fly5'); await key('c',150,100); for(const a of [2,5,10,18]){ await until(c=>c.cloudAge>a,90000); await shot('cloud'+a); } c=await st(); ok(c.driving=='Bomber','the bomber is far enough away',c.gone);
}
if(part=='stealth'){                                         // out of its hall, onto the runway and away
 await goto('B-2 bomber'); await wait(1500); await shot('b2hall'); await walk(-141,-384.5,2.6); await at(-141,1.7,-384); await key('e'); c=await st(); ok(c.driving=='B-2 bomber','E gets into the B-2',c.driving+' '+c.message);
 await key('c',150,300); await g.keyboard.down('w'); await turn(0,-.05); c=await until(c=>c.z<-436,120000); ok(c.z<-436,'it rolls out of its hall',c.z.toFixed(0)); await g.evaluate(()=>0); await turn(-Math.PI/2,.05); c=await until(c=>c.x>-128,90000); await turn(-Math.PI/2,.25);
 c=await until(c=>c.flying,180000); ok(c.flying,'it takes off',c.speed.toFixed(0)); await shot('b2up'); c=await until(c=>c.height>70,180000); ok(c.height>70,'and climbs',c.height); await turn(-Math.PI/2-.8,.02); await wait(2500); await shot('b2fly'); await g.keyboard.up('w'); await key('f',200,300); c=await st(); ok(c.nukes+c.clouds>0,'F drops the bomb',c.message);
}
if(part=='fetch'){                                           // every vehicle from the Q screen, one after the other
 const names=['Tank','Bus','Boat','Bomber','B-2 bomber','Airliner','Fighter jet']; await goto('Downtown');
 for(const n of names){ await key('q'); await wait(700); let s=await st(); if(!s.ui['Bomber']) try{ await press(g,'Vehicles',4000); }catch{} for(let i=0;i<16&&!((s=await st()).ui[n]?.[1]<525&&s.ui[n][1]>95);i++){ await g.mouse.move(680,400); await g.mouse.wheel({deltaY:i<8?150:-250}); await wait(400); }
  if(n=='Tank') await shot('fetch-q'); await press(g,n); c=await until(c=>c.driving==n,120000); ok(c.driving==n,'Q brings: '+n,c.message+' '+[c.x,c.y,c.z].map(v=>v.toFixed(0))); await wait(700); await shot('fetch-'+n.replace(/ /g,'')); }
}
if(part=='jet'){                                             // through the sound barrier, low over the city
 await key('q'); await wait(700); if(!(await st()).ui['Fighter jet']) try{ await press(g,'Vehicles',4000); }catch{} for(let i=0;i<8&&!(await st()).ui['Fighter jet'];i++){ await g.mouse.move(680,400); await g.mouse.wheel({deltaY:200}); await wait(400); } await press(g,'Fighter jet'); c=await until(c=>c.driving=="Fighter jet",120000); ok(c.driving=='Fighter jet','Q brings the fighter jet',c.message);
 await g.keyboard.down('w'); await turn(-Math.PI/2,.12); c=await until(c=>c.flying,180000); ok(c.flying,'it takes off',c.speed.toFixed(0)); await turn(-Math.PI/2,.3); await until(c=>c.height>25,60000);
 const steer=async(x,y,z)=>{ const c=await st(),dx=x-c.x,dz=z-c.z,yaw=Math.atan2(-dx,-dz),p=Math.atan2(y-c.y,Math.hypot(dx,dz)),dy=Math.atan2(Math.sin(yaw-c.yaw),Math.cos(yaw-c.yaw)); await g.evaluate((x,y)=>Module._fr_look(x,y),-Math.max(-.5,Math.min(.5,dy))/.0021,-(p-c.pitch)/.0021); return c; };
 for(let k=0;k<200;k++){ c=await steer(100,80,-60); if(c.z>-440) break; await wait(60); } await g.keyboard.down('Shift'); const trace=[]; let cone=0,most=0,shots=0; for(let k=0;k<400;k++){ c=await steer(...(c.z<-120?[100,75,-60]:[300,50,230])); most=Math.max(most,c.speed); if(!cone&&c.speed>179){cone=1; await shot('cone');} if(c.boomed>20&&shots<3&&k%3==0) await shot('boom'+shots++); if(k%4==0) trace.push([c.x,c.height,c.z,c.speed,c.boomed].map(Math.round).join(' ')); if(c.z>330||!c.driving) break; await wait(60); }
 c=await st(); ok(most>190,'faster than sound',most.toFixed(0)+' m/s'); ok(c.boomed>50,'windows burst',c.boomed+'\n'+trace.join(' | ')); ok(c.driving=='Fighter jet','and it still flies',c.message); await g.keyboard.up('Shift'); await g.keyboard.up('w'); await shot('jetafter');
}
if(part=='tank'){
 await goto('Tanks'); await wait(1500); await walk(-213,-389.4,3.2); await at(-213,1.6,-386); await key('e'); c=await st(); ok(c.driving=='Tank','E gets into the tank',c.driving+' '+c.message); await at(-222.6,3,-398.6); await wait(1500); await shot('tank1');
 const w0=(await st()).gone; await key('f',200,100); await shot('tank2'); c=await until(c=>c.gone>w0,20000); ok(c.gone>w0,'F fires the gun, and the shell breaks the gate',c.gone-w0); await g.keyboard.down('w'); c=await until(c=>Math.abs(c.speed)>5,30000); await g.keyboard.up('w'); ok(Math.abs(c.speed)>5,'W drives'); await shot('tank3');
}
if(part=='heli'){
 await goto('Helicopters'); await wait(1500); await walk(-282,-420.6,2.8); await at(-282,1.6,-424); await key('e'); c=await st(); ok(c.driving=='Helicopter','E gets into the helicopter',c.driving+' '+c.message); await shot('heli1');
 await g.keyboard.down('Space'); c=await until(c=>c.height>14,60000); await g.keyboard.up('Space'); ok(c.height>14,'Space lifts it',c.height); await shot('heli2'); await g.keyboard.down('w'); c=await until(c=>c.speed>12,60000); await shot('heli3'); await g.keyboard.up('w'); ok(c.speed>3,'W flies on',c.speed);
 await key('f',200,100); c=await st(); ok(c.busy>=1,'F fires a rocket',c.busy); await g.keyboard.down('Shift'); c=await until(c=>c.height<1.6,90000); await g.keyboard.up('Shift'); ok(c.height<1.6&&c.condition>.8,'Shift lands it',c.height+' '+c.condition); await key('e'); c=await st(); ok(c.driving=='','E gets out');
}
if(part=='screens'){ await key('q'); await wait(800); await shot('q'); await key('q'); await key('m'); await wait(1500); await shot('map'); }
if(part=='crane'){
 await goto('Helicopters'); await wait(1500); await walk(-240,-410,3.4); await at(-240,1.2,-414); await key('e'); c=await st(); ok(c.driving=='Wrecking crane','E gets into the crane',c.driving+' '+c.message); await wait(1000); await shot('crane1'); await key('f',200,1500); await shot('crane2'); await key('r',200,300); c=await st(); ok(/cable/.test(c.message),'R changes the cable',c.message); await wait(1000); await shot('crane3');
}
console.log(part,bad,'failed'); await b.close(); process.exit(bad?1:0);
