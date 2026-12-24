// Sound: it starts with Play, the right sounds come with the right events, it never clips, and mute and the volume are kept.
import {open,ready} from './lib.mjs'; const wait=ms=>new Promise(r=>setTimeout(r,ms));
const {b,g}=await open('http://localhost:8123/game',700,400); await ready(g); await g.setBypassCSP(true); await g.evaluate(()=>localStorage.setItem('fracture-settings','render_scale 0.4\nauto_scale 0\n')); await g.reload(); await ready(g);
let bad=0; const check=(n,ok,...v)=>{ if(!ok) bad++; console.log(ok?'PASS':'FAIL',n,JSON.stringify(v)); };
const st=async()=>JSON.parse(await g.evaluate(()=>Module.ccall('fr_state','string',[],[]))), so=async()=>JSON.parse(await g.evaluate(()=>FractureSound.state()));
const press=async(k,ms=200)=>{ await g.keyboard.press(k,{delay:ms}); await wait(300); };
const until=async(f,ms=15000)=>{ const t=Date.now(); let s; do { s=await so(); if(f(s)) return s; await wait(150);} while(Date.now()-t<ms); return s; };
const aim=async(yaw,pitch)=>{ for(let i=0;i<60;i++){ const s=await st(); const dy=Math.atan2(Math.sin(yaw-s.yaw),Math.cos(yaw-s.yaw)), dp=pitch-s.pitch; if(Math.abs(dy)<0.02&&Math.abs(dp)<0.02) return;
  await g.evaluate((x,y)=>Module.ccall('fr_look',null,['number','number'],[x,y]),-dy/0.0021,-dp/0.0021); await wait(180);} };
const at=async(x,y,z)=>{ const s=await st(); const dx=x-s.x,dz=z-s.z,h=Math.hypot(dx,dz); await aim(Math.atan2(-dx,-dz),Math.atan2(y-(s.y+1.62),h)); };
const go=async n=>{ await g.evaluate(n=>{Module.ccall('fr_scene',null,['string'],[n]);Module.ccall('fr_unfreeze',null,[],[]);},n); await wait(900); };
// Records what goes to the speakers on the audio thread, so that nothing is missed: the loudest sample and the average.
const listen=ms=>g.evaluate(async ms=>{ const out=FractureSound.output(),c=out.context;
  if(!window.ear){ await c.audioWorklet.addModule('data:text/javascript,'+encodeURIComponent(`registerProcessor('ear',class extends AudioWorkletProcessor{constructor(){super();this.top=this.sum=this.n=0;this.port.onmessage=()=>{this.port.postMessage([this.top,Math.sqrt(this.sum/Math.max(1,this.n))]);this.top=this.sum=this.n=0;};}process(i){for(const x of i[0])for(const v of x){this.top=Math.max(this.top,Math.abs(v));this.sum+=v*v;this.n++;}return true;}})`)); window.ear=new AudioWorkletNode(c,'ear'); out.connect(ear); }
  const ask=()=>new Promise(r=>{ ear.port.onmessage=e=>r(e.data); ear.port.postMessage(0); }); await ask(); await new Promise(r=>setTimeout(r,ms)); const [top,mean]=await ask(); return {top:+top.toFixed(3),mean:+mean.toFixed(4)}; },ms);
let s=await so(); check('silent until Play is pressed',s.state==='none',s.state);
await g.mouse.click(350,200); s=await until(s=>s.state==='running'&&s.waiting===0); check('Play starts it and all sounds are made',s.state==='running'&&s.waiting===0,s.state,s.waiting);
await go('City gate'); s=await until(s=>s.loops.City); check('the city hums and nothing else is loud',s.loops.City>0.1&&!s.loops.Engine&&!s.loops.Rumble&&!s.loops.Fire,s.loops);
const quiet=await listen(1500); check('quiet at first',quiet.mean>0.0005&&quiet.top<0.25,quiet);
await g.keyboard.down('w'); s=await until(s=>s.heard.Step>=3); await g.keyboard.up('w'); check('footsteps',s.heard.Step>=3,s.heard);
await go('building'); await g.keyboard.down('w'); for(let i=0;i<40&&!((await st()).far>0&&(await st()).far<2.4);i++) await wait(150); await g.keyboard.up('w');
await press('2'); for(let i=0;i<7&&(await st()).tool!==2;i++) await press('2'); let was=await so(); for(let i=0;i<5;i++) await press('f'); s=await so(); check('the hammer swings and knocks',s.heard.Swish>(was.heard.Swish||0)&&['KnockStone','KnockGlass','Brick','Glass','Concrete'].some(k=>(s.heard[k]||0)>(was.heard[k]||0)),s.heard);
await press('3'); was=await so(); let l=listen(2500); await press('f'); await wait(500); await press('f'); l=await l; s=await so(); check('a gun bangs, loudly but without clipping',['Scatter','Rifle'].some(k=>(s.heard[k]||0)>0)&&l.top>quiet.top*2&&l.top<=1,l,s.heard);
await press('4'); for(let i=0;i<7&&(await st()).tool!==3;i++) await press('4'); for(const [y,p] of [[0,0],[0.1,-0.1],[-0.1,-0.1]]) { const q=await st(); await aim(q.yaw+y,p); await press('f'); } s=await so(); check('placing a charge clicks',s.heard.Click>0,s.heard.Click,(await st()).charges);
await g.keyboard.down('s'); await wait(2500); await g.keyboard.up('s'); l=listen(6000); await press('r'); s=await until(s=>s.heard.Blast>0&&s.loops.Rumble,5000); check('charges go off and the pieces rumble',s.heard.Blast>0&&s.loops.Rumble>0,s.heard,s.loops); l=await l; check('loud, and still no clipping',l.top>0.2&&l.top<=1,l,'voices',s.voices,'left out',s.dropped);
await go('City gate'); await at(114.5,0.9,29.6); await g.keyboard.down('w'); for(let i=0;i<60;i++){ const q=await st(); if(Math.hypot(q.x-114.5,q.z-29.6)<3) break; await wait(150);} await g.keyboard.up('w'); await at(114.5,0.9,29.6); await press('e'); s=await until(s=>s.loops.Engine||s.loops.Diesel,5000); check('the engine runs',(s.loops.Engine||s.loops.Diesel)>0.1,(await st()).driving,s.loops);
await press('e'); s=await until(s=>!s.loops.Engine&&!s.loops.Diesel,5000); check('and stops when you get out',!s.loops.Engine&&!s.loops.Diesel,s.loops);
await press('Tab'); await wait(700); await g.screenshot({path:'sound-menu.png'}); await press('Tab');
await g.evaluate(()=>localStorage.setItem('fracture-settings','render_scale 0.4\nauto_scale 0\nvolume 0.5\nmuted 1\n')); await g.reload(); await ready(g); await g.mouse.click(350,200); s=await until(s=>s.volume===0,8000); await wait(600); l=await listen(900); check('mute is kept and really silent',s.volume===0&&l.top<0.001,s.volume,l);
console.log(bad,'failed'); await b.close(); process.exit(bad?1:0);
