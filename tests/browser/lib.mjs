import p from 'puppeteer-core';
export async function open(url='http://localhost:8123/game',w=1366,h=768){
 const b=await p.launch({executablePath:'/usr/bin/google-chrome',headless:'new',args:['--no-sandbox','--use-angle=swiftshader','--enable-unsafe-swiftshader','--ignore-gpu-blocklist',`--window-size=${w},${h}`],defaultViewport:{width:w,height:h},protocolTimeout:300000});
 const g=await b.newPage(); g.on('console',m=>console.log('[page]',m.text().slice(0,1500))); g.on('pageerror',e=>console.log('[error]',String(e).slice(0,1500)));
 g.on('dialog',d=>{ g.asked=d.type(); d.accept().catch(()=>{}); }); await g.goto(url); return {b,g};}
export async function ready(f){const t=Date.now(); await f.waitForFunction(()=>!document.getElementById('bar')||document.getElementById('bar').hidden,{timeout:240000,polling:200}); console.log('loaded in',Date.now()-t,'ms:',await f.$eval('#go',e=>e.textContent),'|',await f.$eval('#note',e=>e.textContent));}
