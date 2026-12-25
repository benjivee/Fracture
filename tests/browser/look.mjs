// Pictures of every screen. node look.mjs 768|620
import {open,ready,press as ui} from './lib.mjs'; const wait=ms=>new Promise(r=>setTimeout(r,ms));
const h=Number(process.argv[2]||768), only=process.argv[3], {b,g}=await open(undefined,1366,h); g.removeAllListeners('console'); g.on('console',m=>/error|fail|gl/i.test(m.text())&&console.log(m.text().slice(0,300)));
await ready(g); await g.evaluate(()=>localStorage.setItem('fracture-settings','render_scale 0.7\nauto_scale 0\n')); await g.reload(); await ready(g); await wait(700);
const shot=n=>g.screenshot({path:`s${h}-${n}.png`}), key=async(k)=>{ await g.keyboard.press(k,{delay:150}); await wait(700); };
const st=async()=>JSON.parse(await g.evaluate(()=>Module.ccall('fr_state','string',[],[])));
await shot('home'); await g.click('#help'); await wait(300); await shot('home-keys');
await g.click('#go'); await wait(1200);
const go=async n=>{ await g.evaluate(n=>{Module.ccall('fr_scene',null,['string'],[n]); Module._fr_unfreeze();},n); await wait(600); };
await go('City gate'); await wait(500);
if(!only||only==='map'){ await key('m'); for(let i=0;i<60;i++){ const s=await st(); if(s.mapFresh>=20||i>50){ console.log('fresh',s.mapFresh); break;} await wait(500);} await wait(600); await shot('map'); let s=await st(); const p=s.mapPins.Lighthouse; await g.mouse.move(p[0],p[1],{steps:3}); await wait(5000); await shot('map-pick'); await g.mouse.move(700,380); for(let i=0;i<8;i++){ await g.mouse.wheel({deltaY:-120}); await wait(150);} await wait(2500); await shot('map-zoom'); await key('m'); }
if(!only||only==='q'){ await key('q'); for(const t of ['Tools','Vehicles','Disasters','Objects','Recordings']){ await ui(g,t); await shot('q-'+t); } await key('q'); }
if(only==='rail'){ await key('Tab'); await shot('rail'); }
if(!only||only==='tab'){ await key('Tab'); for(const t of ['Tools','Objects','World','Physics','Graphics','Controls']){ await ui(g,t); await shot('tab-'+t); } await ui(g,'Challenges'); await shot('board'); await key('ArrowRight'); await shot('awards'); }
await b.close();
