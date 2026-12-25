// The menu and the picker from a file on disk: every page opens, a setting is kept, a tool is taken.
import {open,ready,press as ui} from './lib.mjs'; import fs from 'fs';
const wait=ms=>new Promise(r=>setTimeout(r,ms)); let bad=0; const check=(n,ok,...x)=>{ console.log(ok?'ok  ':'FAIL',n,...x); if(!ok) bad++; };
fs.copyFileSync(process.env.PAGE||new URL('../../build-web/index.html',import.meta.url),'/tmp/index.html');
const {b,g}=await open('file:///tmp/index.html',1366,768); g.removeAllListeners('console'); await ready(g); await g.click('#go'); await wait(800);
const st=async()=>JSON.parse(await g.evaluate(()=>Module.ccall('fr_state','string',[],[])));
const until=async f=>{ const t=Date.now(); let c; do { c=await st(); if(f(c)) break; await wait(150); } while(Date.now()-t<8000); return c; };
await g.keyboard.press('Tab',{delay:200}); await wait(1000);
for(const [n,p] of [['Tools',0],['Objects',1],['Physics',2],['Graphics',3],['World',4],['Controls',5]]){ await ui(g,n); const c=await st(); check(n+' opens',c.page===p,c.page); }
await ui(g,'Graphics'); await ui(g,'High'); let c=await st(); check('High graphics',c.msaa===4&&c.scale===1,c.msaa,c.scale);
await ui(g,'Tools'); await ui(g,'Rifle'); c=await st(); check('a tool from the menu',c.tool===13,c.tool);
await ui(g,'Mute'); await ui(g,'Continue'); c=await st(); check('Continue closes it',c.menu===0); const kept=await g.evaluate(()=>localStorage.getItem('fracture-settings')); check('the settings are kept',/msaa 4/.test(kept)&&/muted 1/.test(kept));
await g.reload(); await ready(g); check('also after a reload',(await st()).msaa===4); await g.evaluate(()=>localStorage.setItem('fracture-settings','render_scale 0.4\nauto_scale 0\n')); await g.reload(); await ready(g); await g.click('#go'); await wait(1200);
for(const [t,b2] of [['Vehicles','Racer'],['Disasters','Tornado'],['Objects','Barrel'],['Recordings','Last minute'],['Tools','Laser']]){ await g.keyboard.press('q',{delay:200}); await wait(500); await ui(g,t); c=await until(c=>b2 in c.ui); check(t+' in the picker',b2 in c.ui); if(t==='Tools'){ await ui(g,b2); c=await st(); check('a tool from the picker, which closes',c.tool===11&&!c.menu,c.tool); } else await g.keyboard.press('q',{delay:200}); await wait(400); }
await g.keyboard.press('q',{delay:200}); await ui(g,'Back to the game'); check('Back to the game',(await st()).menu===0);
await g.keyboard.press('Tab',{delay:200}); await ui(g,'Challenges'); check('Challenges',(await st()).board===1); await ui(g,'Close'); check('its cross closes it',(await st()).menu===0);
console.log(bad,'failed'); await b.close(); process.exit(bad?1:0);
