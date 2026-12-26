import p from 'puppeteer-core';
export async function open(url=process.env.URL||'http://localhost:8123/game',w=1366,h=768){
 const b=await p.launch({executablePath:'/usr/bin/google-chrome',headless:'new',args:['--no-sandbox','--use-angle=swiftshader','--enable-unsafe-swiftshader','--ignore-gpu-blocklist',`--window-size=${w},${h}`],defaultViewport:{width:w,height:h},protocolTimeout:300000});
 const g=await b.newPage(); g.on('console',m=>console.log('[page]',m.text().slice(0,1500))); g.on('pageerror',e=>console.log('[error]',String(e).slice(0,1500)));
 g.on('dialog',d=>{ g.asked=d.type(); d.accept().catch(()=>{}); }); await g.goto(url); return {b,g};}
export async function ready(f){const t=Date.now(); await f.waitForFunction(()=>!document.getElementById('bar')||document.getElementById('bar').hidden,{timeout:240000,polling:200}); console.log('loaded in',Date.now()-t,'ms:',await f.$eval('#go',e=>e.textContent),'|',await f.$eval('#note',e=>e.textContent));}

// Clicks the button with this word on the open screen; a longer label is found by its beginning.
export async function press(g,label,ms=12000){ const st=async()=>JSON.parse(await g.evaluate(()=>Module.ccall('fr_state','string',[],[]))), t=Date.now(); let p,s;
 do { s=await st(); const k=Object.keys(s.ui); p=s.ui[label]||s.ui[k.find(n=>n.startsWith(label))]; if(p) break; await new Promise(r=>setTimeout(r,150)); } while(Date.now()-t<ms);
 if(!p) throw new Error('no button '+label+' among '+Object.keys(s.ui).join(' | ')); await g.mouse.move(p[0],p[1],{steps:3}); await new Promise(r=>setTimeout(r,500)); await g.mouse.click(p[0],p[1],{delay:250}); await new Promise(r=>setTimeout(r,600)); }
