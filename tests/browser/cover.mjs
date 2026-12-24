// The start screen must be gone for good once the game runs: through play, menus, a resize and full screen. It must come back when the game fails.
import {open,ready} from './lib.mjs';
const wait=ms=>new Promise(r=>setTimeout(r,ms)); let bad=0; const ok=(v,what,more='')=>{console.log(v?'ok  ':'FAIL',what,more); if(!v) bad++;};
const {b,g}=await open('http://localhost:8123/game',900,520); await ready(g);
ok(await g.evaluate(()=>!!document.getElementById('cover')),'the start screen is there to begin with');
await g.mouse.click(500,200); await wait(600);
await g.evaluate(()=>{ window.seen=0; window.frames_=0; const f=()=>{ frames_++; const c=document.getElementById('cover'); if(c&&!c.hidden) seen++; requestAnimationFrame(f); }; f(); });
const key=async(k,d=150)=>{await g.keyboard.press(k,{delay:d}); await wait(300);};
await g.keyboard.down('w'); await wait(1500); await g.keyboard.up('w');
for(const k of ['f','Tab','Tab','q','q','j','j','c','t','4','f','r']) await key(k);
await g.setViewport({width:1100,height:600}); await wait(800); await g.evaluate(()=>Module.fullscreen(true)); await wait(800); await g.evaluate(()=>document.exitPointerLock()); await wait(600); await key('Escape'); await wait(600);
const r=await g.evaluate(()=>[seen,frames_,getComputedStyle(document.getElementById('canvas')).opacity]); ok(r[0]===0&&r[1]>20,'it never comes back while playing',`${r[0]} of ${r[1]} frames`); ok(r[2]==='0.999','the game is always mixed into the page',r[2]);
await g.evaluate(()=>Module.fail('test')); await wait(300); ok(await g.evaluate(()=>{const c=document.getElementById('cover'); return !!c&&c.getClientRects().length>0&&document.getElementById('go').textContent==='Reload'&&document.getElementById('note').textContent==='test';}),'but it does when the game stops');
await b.close(); console.log(bad,'failed'); process.exit(bad?1:0);
