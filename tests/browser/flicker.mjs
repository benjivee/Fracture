// A picture of a world that stands still must not change. With very much in view older versions left things out of some pictures: the ground, and the tool in hand.
import {open,ready} from './lib.mjs'; const wait=ms=>new Promise(r=>setTimeout(r,ms));
const {b,g}=await open('about:blank',640,360); g.removeAllListeners('console');
await g.evaluateOnNewDocument(()=>{ try{ localStorage.setItem('fracture-settings','auto_scale 0\nrender_scale 0.5\nmsaa 1\nshadow_size 2048\nambient_occlusion 1\nfine 1\ndebris 1200'); }catch{}
 window.sizes=[]; const o=WebGL2RenderingContext.prototype.bufferData; WebGL2RenderingContext.prototype.bufferData=function(t,d,u,s,l){ const n=l||(d&&d.byteLength)||d; if(u===this.STREAM_DRAW&&n>200000) window.sizes.push(n/80); return o.apply(this,arguments); }; });
await g.goto(process.env.URL||'http://localhost:8123/'); await ready(g); await g.click('#go'); await wait(300); let bad=0;
for(const scene of ['spot 560 45 60 1.5 -0.3']){ await g.evaluate(n=>Module.ccall('fr_scene',null,['string'],[n]),scene); await wait(300);
 const r=await g.evaluate(async()=>{ const c=document.querySelector('#canvas'),t=document.createElement('canvas'); t.width=160; t.height=90; const x=t.getContext('2d',{willReadFrequently:true}), next=()=>new Promise(r=>requestAnimationFrame(()=>r())); let last,per=[];
  for(let k=0;k<26;k++) await next();                       // every shadow map is new once
  window.sizes.length=0;
  for(let k=0;k<26;k++){ await next(); x.drawImage(c,0,0,160,90); const f=x.getImageData(0,0,160,90).data; if(last){ let n=0; for(let i=0;i<f.length;i+=4) if(Math.abs(f[i]-last[i])+Math.abs(f[i+1]-last[i+1])>40) n++; per.push(n); } last=f; } return {per,most:Math.max(...window.sizes)}; });
 const worst=Math.max(...r.per); if(worst>20||r.most<24576) bad++;
 console.log(scene,'| most things in one picture:',r.most,'| points that jump, of 14400:',worst); }
console.log(bad?'FAILED':'PASSED'); await b.close(); process.exit(bad?1:0);
