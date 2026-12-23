// Plays jobs with real keys: the board, a job won with the crane, one lost, one with charges, leaving, research, awards and saving.
import {open,ready} from './lib.mjs'; const part=process.argv[2]||'all';
const wait=ms=>new Promise(r=>setTimeout(r,ms)); let bad=0;
const {b,g}=await open(); g.removeAllListeners('console'); await ready(g);
const st=async()=>JSON.parse(await g.evaluate(()=>Module.ccall('fr_state','string',[],[])));
const ok=(v,what,more='')=>{console.log(v?'ok  ':'FAIL',what,more); if(!v) bad++;};
const key=async(k,d=250,w=700)=>{await g.keyboard.press(k,{delay:d}); await wait(w);};
const until=async(f,ms=60000)=>{const t=Date.now(); let c; do{c=await st(); if(f(c)) return c; await wait(300);}while(Date.now()-t<ms); return c;};
const click=async(x,y)=>{await g.mouse.move(x,y,{steps:3}); await wait(500); await g.mouse.down(); await wait(300); await g.mouse.up(); await wait(900);};
const turn=async(yaw,pitch)=>{for(let i=0;i<60;i++){const c=await st(); let dy=Math.atan2(Math.sin(yaw-c.yaw),Math.cos(yaw-c.yaw)),dp=pitch-c.pitch; if(Math.abs(dy)<.02&&Math.abs(dp)<.02) return; await g.evaluate((x,y)=>Module._fr_look(x,y),-dy/.0021,-dp/.0021); await wait(300);}};
const begin=async save=>{await g.evaluate(s=>s?localStorage.setItem('fracture-career',s):localStorage.removeItem('fracture-career'),save); await g.evaluate(()=>localStorage.setItem('fracture-settings','render_scale 0.4\nauto_scale 0\n')); await g.reload(); await ready(g); await g.mouse.click(700,300); await wait(900);};
if(part=='all'||part=='1'){
 await begin(''); let c=await st(); ok(c.money==0&&c.stars==0&&c.awards==0,'a new player has nothing',`$${c.money}, ${c.awards} awards`);
 await key('q'); c=await st(); ok(c.picker==1,'Q opens the picker'); await g.screenshot({path:'j0.png'}); await click(680,120); c=await st(); ok(c.board==1,'its button opens the job board'); 
 await key('ArrowDown'); c=await st(); ok(c.chosen=='swing','the down arrow chooses the next job',c.chosen);
 await key('Enter'); c=await until(c=>c.jobState==1); ok(c.job=='swing'&&c.jobState==1&&!c.menu,'Enter starts it, and the clock waits'); await g.screenshot({path:'j1.png'});
 await key('3'); c=await st(); ok(c.tool!=2,'the hammer is locked on this job',c.message);
 await key('z'); c=await st(); ok(c.spawned==0,'nothing can be spawned');
 await turn(Math.atan2(-(57-c.x),-(47.3-c.z)),-.12); c=await st(); console.log('    aims at',c.aim,c.far.toFixed(1),c.x.toFixed(1),c.z.toFixed(1));
 for(let i=0;i<6&&c.jobState<3;i++){ await key('e'); const t=c.jobTime; c=await until(c=>c.jobState>=3||c.jobTime>t+7.5,30000); console.log('    swing',i+1,c.done+'%','state',c.jobState,c.jobTime.toFixed(0)+'s'); if(i==0) await g.screenshot({path:'j2.png'}); }
 await g.screenshot({path:'j2.png'}); c=await until(c=>c.jobState>=4,150000); ok(c.jobState==4,'the crane brings the gatehouse down',c.done+'%'); ok(c.money>0&&c.stars>0&&c.board==2,'stars and money on the result',`${c.stars} stars, $${c.money}, ${c.awards} awards`); await wait(900); await g.screenshot({path:'j3.png'});
 const saved=await g.evaluate(()=>localStorage.getItem('fracture-career')); ok(/job swing [1-3]/.test(saved),'it is saved',saved.replace(/\n/g,', '));
 await g.reload(); await ready(g); const d=await st(); ok(d.stars==c.stars&&d.money>=c.money,'and still there after a reload',`${d.stars} stars, $${d.money}`);
}
if(part=='all'||part=='2'){
 await begin('money 1000\njob first 3 0\njob swing 3 0\n'); await key('j'); let c=await st(); ok(c.board==1,'J opens the board');
 await key('ArrowDown'); await key('ArrowDown'); await key('Enter'); c=await until(c=>c.jobState==1); ok(c.job=='warmup'&&c.tool==3,'the charges job starts with charges in hand',c.chosen);
 const y0=c.yaw; for(const dy of [-.3,-.1,.1,.3]){ await turn(y0+dy,-.08); await key('f'); } c=await st(); console.log('    walks up',c.aim,c.far);
 for(const dy of [-.2,-.42,.2,.45,0]) if((await st()).charges<4){ await turn(y0+dy,-.03); await key('f'); }
 c=await st(); ok(c.charges==4&&c.used==4,'four charges placed and counted',c.charges+' '+c.used); ok(c.jobState==2,'the clock runs'); await g.screenshot({path:'j4.png'});
 await key('f'); c=await st(); ok(c.charges==3&&c.used<=4,'clicking a charge takes it back',c.charges+' '+c.used); await key('f'); c=await st(); ok(c.charges==4,'and it can be placed again');
 await key('r'); c=await until(c=>c.jobState>=4,90000); ok(c.jobState>=4&&c.board==2,'the result comes by itself',`state ${c.jobState}, ${c.done}%`); await wait(900); await g.screenshot({path:'j5.png'});
 await key('Escape'); c=await st(); ok(!c.menu&&c.jobState==0,'Esc goes back to free play'); await key('4'); await key('f'); await key('z'); c=await st(); ok(c.spawned==1,'spawning works again');
}
if(part=='all'||part=='3'){
 await begin('money 3000\njob first 3 0\njob swing 3 0\njob warmup 3 0\n'); await key('j'); await key('ArrowRight'); await key('ArrowRight'); let c=await st(); ok(c.tab==2,'the right arrow turns the page');
 await click(1034,220); c=await st(); ok(c.money==2600,'research costs money, and pays an award',`$${c.money}`); await g.screenshot({path:'j6.png'});
 await key('ArrowLeft'); await key('ArrowLeft'); await key('ArrowUp'); await key('ArrowUp'); await key('ArrowUp'); await key('ArrowUp'); c=await st(); await key('Enter'); c=await until(c=>c.jobState==1); ok(c.job=='first'&&Math.abs(c.hammer-1.6)<.01,'the job uses the better hammer',c.hammer);
 await key('q'); c=await st(); await g.screenshot({path:'j7.png'}); await click(777,317); c=await st(); ok(c.jobState==0&&!c.menu&&Math.abs(c.hammer-1)<.01,'leaving gives the free play hammer back',`${c.jobState} ${c.hammer}`);
 await key('Tab'); await g.screenshot({path:'j8.png'}); await click(246,677); c=await st(); ok(c.board==1,'the menu has the board too'); await key('ArrowRight'); await key('Enter'); c=await until(c=>c.jobState==1); ok(c.job=='sixty','a challenge starts',c.job);
 await key('3'); await key('f'); c=await until(c=>c.jobTime>4,60000); ok(c.jobState==2&&c.jobTime>4,'its clock runs after the first swing',c.jobTime.toFixed(1)+'s');
 await key('j'); await key('ArrowDown'); await key('Enter'); c=await until(c=>c.job=='single'&&c.jobState==1); ok(c.job=='single'&&c.tool==3,'another one can be started from the board');
 await turn(c.yaw,-1); await key('f'); c=await st(); ok(c.used==1,'the only charge is on the road'); await turn(c.yaw+1.2,-.05); await g.keyboard.down('w'); await wait(2500); await g.keyboard.up('w'); await key('r'); c=await until(c=>c.jobState>=4,90000); ok(c.jobState==5&&c.stars==9&&c.board==2,'a wasted charge loses it',`${c.done} parts`); await wait(900); await g.screenshot({path:'j9.png'});
}
console.log(part,bad,'failed'); await b.close(); process.exit(bad?1:0);
