// The small map and the M map show buildings with their real outline: Meridian tower is round, on both, whole and in ruins.
import {open,ready} from './lib.mjs'; const wait=ms=>new Promise(r=>setTimeout(r,ms));
const {b,g}=await open(undefined,1366,768); let bad=0; g.removeAllListeners('console'); g.on('pageerror',e=>{ console.log('FAIL page error',e.message); bad++; });
await ready(g); await g.evaluate(()=>localStorage.setItem('fracture-settings','render_scale 0.7\nauto_scale 0\n')); await g.reload(); await ready(g); await g.click('#go'); await wait(500);
const st=async()=>JSON.parse(await g.evaluate(()=>Module.ccall('fr_state','string',[],[])));
const check=(n,ok,...x)=>{ console.log(ok?'ok  ':'FAIL',n,...x.map(v=>typeof v==='string'?v:JSON.stringify(v))); if(!ok) bad++; };
const go=async n=>{ await g.evaluate(n=>{Module.ccall('fr_scene',null,['string'],[n]); Module._fr_unfreeze();},n); await wait(2500); };
// The colours at places of the world on the small map, read from a screenshot.
const small=async(name,places)=>{ const s=await st(), mid=[Math.min(Math.max(s.x,-324+70),736-70),Math.min(Math.max(s.z,-500+56),292-56)], shot=await g.screenshot({path:name+'.png',encoding:undefined}); const url='data:image/png;base64,'+Buffer.from(shot).toString('base64');
 const at=places.map(([x,z])=>[24+(x-mid[0]+70)*1.3,20+(z-mid[1]+56)*1.3]);
 return g.evaluate(async(url,at)=>{ const i=new Image(); i.src=url; await i.decode(); const c=document.createElement('canvas'); c.width=i.width; c.height=i.height; const x=c.getContext('2d',{willReadFrequently:true}); x.drawImage(i,0,0); const k=i.width/innerWidth; return at.map(([u,v])=>[...x.getImageData(Math.round(u*k),Math.round(v*k),1,1).data].slice(0,3)); },url,at); };
const T=[306,12], r=9.2, corners=[[-1,-1],[1,-1],[1,1],[-1,1]].map(([a,c])=>[T[0]+a*r*0.93,T[1]+c*r*0.93]), inside=[[T[0]+5,T[1]],[T[0]-5,T[1]],[T[0],T[1]+5]];
await go('Meridian tower'); let s=await st(); let c=await small('outlines',[...inside,...corners]);
check('the middle of the tower is drawn',c.slice(0,3).every(p=>p[0]>180&&p[2]>180),c.slice(0,3)); check('the corners of its square are not',c.slice(3).every(p=>p[0]<150),c.slice(3));
await go('tower down 6'); await g.keyboard.press('m',{delay:150}); await wait(2500); s=await st(); { const p=[(312-s.mapView[0])*s.mapView[2],(39-s.mapView[1])*s.mapView[2]]; await g.mouse.move(p[0],p[1],{steps:3}); await wait(500); await g.mouse.click(p[0],p[1],{delay:250}); await wait(2500); } await wait(1500); s=await st(); console.log('at',s.x,s.z); c=await small('outlines-down',[...inside,...corners]);
check('in ruins it has the same shape in another colour',c.slice(0,3).every(p=>p[0]>140&&p[2]<120)&&c.slice(3).every(p=>p[0]<150&&p[1]<150),c);
await g.keyboard.press('m',{delay:150}); await wait(3500); s=await st(); check('M opens the map',s.map===1);
const p=[(T[0]-s.mapView[0])*s.mapView[2],(T[1]-s.mapView[1])*s.mapView[2]]; await g.mouse.move(p[0],p[1],{steps:3}); for(let i=0;i<9;i++){ await g.mouse.wheel({deltaY:-120}); await wait(150); } await wait(1500); await g.screenshot({path:'outlines-map.png'});
console.log(bad?bad+' BAD':'ALL OK'); await b.close(); process.exit(bad?1:0);
