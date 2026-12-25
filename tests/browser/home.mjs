// The start screen: every button does what it says.
import {open,ready} from './lib.mjs'; const wait=ms=>new Promise(r=>setTimeout(r,ms));
const {b,g}=await open(undefined,1366,768); let bad=0; g.removeAllListeners('console');
const st=async()=>JSON.parse(await g.evaluate(()=>Module.ccall('fr_state','string',[],[])));
const check=(n,ok,...x)=>{ console.log(ok?'ok  ':'FAIL',n,...x.map(v=>typeof v==='string'?v:JSON.stringify(v))); if(!ok) bad++; };
const until=async(f,ms=20000)=>{ const t=Date.now(); let s; do { s=await st(); if(f(s)) return s; await wait(150);} while(Date.now()-t<ms); return s; };
const button=async t=>{ for(const h of await g.$$('#start button')) if((await h.evaluate(e=>e.textContent))===t){ await h.click(); return true; } return false; };
const again=async()=>{ await g.reload(); await ready(g); await wait(300); };
await ready(g); await g.evaluate(()=>localStorage.setItem('fracture-settings','render_scale 0.4\nauto_scale 0\n')); await again(); await g.screenshot({path:'home.png'});
let s; const text=await g.$eval('#cover',e=>e.innerText); check('nothing about jobs, money or upgrades',!/\bjobs?\b|money|upgrade|research/i.test(text));
await button('Full screen'); await wait(800); check('Full screen',await g.evaluate(()=>!!document.fullscreenElement)&&await g.$('#cover')!==null); check('its button turns round',await button('Leave full screen')); await wait(500);
check('Play',await button('Play')); s=await until(s=>s.clock>0.5); check('starts the game, with the pointer held',s.menu===0&&await g.evaluate(()=>!!document.pointerLockElement)&&await g.$('#cover')===null);
await again(); await button('Pick a place on the map'); s=await until(s=>s.map===1&&s.mapPins.Downtown); check('Pick a place opens the map, with the pointer free',s.map===1&&await g.evaluate(()=>!document.pointerLockElement)); await wait(500);
const p=s.mapPins.Lighthouse; await g.mouse.move(p[0],p[1],{steps:3}); await wait(500); await g.mouse.click(p[0],p[1],{delay:250}); s=await until(s=>!s.menu); await wait(600); s=await st(); check('and a click there starts the game there',!s.menu&&Math.hypot(s.x-337,s.z-236)<2&&await g.evaluate(()=>!!document.pointerLockElement),s.x,s.z);
await again(); await button('Challenges'); s=await until(s=>s.board===1); check('Challenges opens the board',s.board===1&&s.menu===1); await wait(600); await g.screenshot({path:'home-board.png'}); await g.keyboard.press('ArrowRight',{delay:150}); await wait(600); await g.screenshot({path:'home-awards.png'}); await g.keyboard.press('Escape',{delay:150}); s=await until(s=>!s.menu); check('Esc goes on to the game',!s.menu);
await again(); await g.focus('[data-key=KeyM]'); await g.keyboard.press('Enter'); s=await until(s=>s.map===1); check('the buttons work from the keyboard',s.map===1);
await again(); await g.mouse.click(1000,120); s=await until(s=>s.clock>0.3); check('a click beside the buttons plays too',s.clock>0.3&&!s.menu);
await g.setViewport({width:480,height:700}); await again(); await g.screenshot({path:'home-small.png'});
console.log(bad,'failed'); await b.close(); process.exit(bad?1:0);
