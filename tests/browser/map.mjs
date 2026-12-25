// The map, on M and from Tab, World: opens, closes, zooms, and takes the player to the place that is clicked.
import {open,ready} from './lib.mjs'; const wait=ms=>new Promise(r=>setTimeout(r,ms));
const {b,g}=await open(undefined,1366,768); let bad=0; g.removeAllListeners('console');
await ready(g); await g.evaluate(()=>localStorage.setItem('fracture-settings','render_scale 0.4\nauto_scale 0\n')); await g.reload(); await ready(g); await g.click('#go'); await wait(500);
const st=async()=>JSON.parse(await g.evaluate(()=>Module.ccall('fr_state','string',[],[])));
const check=(n,ok,...x)=>{ console.log(ok?'ok  ':'FAIL',n,...x.map(v=>typeof v==='string'?v:JSON.stringify(v))); if(!ok) bad++; };
const until=async(f,ms=20000)=>{ const t=Date.now(); let s; do { s=await st(); if(f(s)) return s; await wait(150);} while(Date.now()-t<ms); return s; };
const go=async n=>{ await g.evaluate(n=>{Module.ccall('fr_scene',null,['string'],[n]); Module._fr_unfreeze();},n); await wait(600); };
const key=async(k,ms=150)=>{ await g.keyboard.press(k,{delay:ms}); await wait(500); }, shot=n=>g.screenshot({path:n+'.png'});
const openIt=async()=>{ await key('m'); return until(s=>s.map===1&&s.mapPins.Downtown); };
const click=async(x,y)=>{ await g.mouse.move(x,y,{steps:3}); await wait(500); await g.mouse.click(x,y,{delay:250}); };
const dist=(s,x,z)=>Math.hypot(s.x-x,s.z-z);
let s,p;
await go('City gate'); s=await openIt(); check('M opens the map',s.map===1&&s.menu===1); check('it shows the whole world',s.mapZoom===1&&Object.keys(s.mapPins).length>40,Object.keys(s.mapPins).length); await wait(600); await shot('map');
const all=Object.values(s.mapPins); check('no two dots cover each other',all.every((a,i)=>all.every((c,j)=>j<=i||Math.hypot(a[0]-c[0],a[1]-c[1])>9)));
check('all dots are on the screen',all.every(a=>a[0]>280&&a[0]<1366&&a[1]>0&&a[1]<768));
await key('m'); s=await until(s=>!s.menu); check('M closes it',s.map===0&&s.menu===0&&dist(s,100,32)<2);
for(const [n,x,y,z] of [['Lighthouse',337,0,236],['Village',278,0,-226],['Tower office',313,64,5],['Inside the Bank',128,0,-0.5],['Hotel rooms',300,19,-6],['Chimney',22,0,46],['School',347,0,-28.5]]){
 s=await openIt(); p=s.mapPins[n]; await g.mouse.move(p[0],p[1],{steps:3}); s=await until(s=>s.mapPick===n,6000); const named=s.mapPick===n; if(n==='Village') await shot('map-pick'); await click(p[0],p[1]); s=await until(s=>!s.menu); await wait(500); s=await st();
 check('a click on '+n,named&&!s.menu&&dist(s,x,z)<2&&Math.abs(s.y-y)<3,s.x,s.y,s.z,s.message); }
// Any spot, by its place in the world.
s=await openIt(); const to=(s,x,z)=>[(x-s.mapView[0])*s.mapView[2],(z-s.mapView[1])*s.mapView[2]];
p=to(s,240,-170); await click(...p); s=await until(s=>!s.menu); check('a click on an empty field',!s.menu&&dist(s,240,-170)<25,s.x,s.z);
s=await openIt(); p=to(s,303,132); await click(...to(s,218,127)); s=await until(s=>!s.menu); check('a click between the containers',!s.menu&&dist(s,218,127)<25,s.x,s.z);
s=await openIt(); await click(...to(s,434,-52)); s=await until(s=>!s.menu); check('a click on a building goes to that building',!s.menu&&dist(s,418,-52)<8,s.x,s.z,s.message);
// Zoom and drag.
s=await openIt(); p=to(s,310,12); await g.mouse.move(...p); await wait(300); for(let i=0;i<8;i++){ await g.mouse.wheel({deltaY:-120}); await wait(120); } s=await until(s=>s.mapZoom>1.5,5000); await wait(700); s=await st(); check('scroll zooms in on the pointer',s.mapZoom>1.5&&Math.hypot(...to(s,310,12).map((v,i)=>v-p[i]))<8,s.mapZoom); await shot('map-zoom');
const was=s.mapView; await g.mouse.move(800,400); await g.mouse.down(); await wait(400); await g.mouse.move(700,340,{steps:6}); await wait(500); await g.mouse.up(); await wait(600); s=await st(); check('a drag moves it and does not travel',s.map===1&&Math.abs((s.mapView[0]-was[0])*s.mapView[2]-100)<8,(s.mapView[0]-was[0])*s.mapView[2]);
await key('-'); await key('-'); s=await st(); check('minus zooms out',s.mapZoom<2.5,s.mapZoom); await key('Escape'); s=await until(s=>!s.menu); check('Esc closes it',s.map===0);
// Keys only.
await go('City gate'); s=await openIt(); await key('ArrowRight'); s=await st(); const first=s.mapPick; await key('d'); s=await st(); check('arrows and D go from place to place',first&&s.mapPick&&s.mapPick!==first,first,s.mapPick); const n=s.mapPick; await key('Enter'); s=await until(s=>!s.menu); check('Enter goes there',!s.menu&&dist(s,100,32)>5&&s.message.startsWith(n),s.message,s.x,s.z);
// From the menu.
await key('Tab'); await until(s=>s.menu===1); await click(350,95); await wait(600); await shot('map-menu'); await click(240,203); s=await until(s=>s.map===1); check('the button in Tab, World opens it',s.map===1); await key('Tab'); s=await until(s=>!s.menu); check('Tab closes it',!s.menu&&!s.map);
// While driving, and on a job.
await g.setViewport({width:1366,height:620}); await go('City gate'); await key('q'); await until(s=>s.menu===1); const drive=process.argv[2]||'1090,285'; await click(...drive.split(',').map(Number)); await until(s=>!s.menu); await wait(1500); s=await until(s=>s.driving); check('at the wheel of a truck',!!s.driving,s.driving);
s=await openIt(); p=s.mapPins.Windmill; await click(...p); s=await until(s=>!s.menu); await wait(500); s=await st(); check('travelling from the driving seat gets you out first',!s.driving&&dist(s,158,-116)<2,s.driving,s.x,s.z);
await key('j'); await until(s=>s.board===1); await key('Enter'); s=await until(s=>s.challenge&&!s.menu); check('in a challenge',!!s.challenge,s.challenge); s=await openIt(); const q=[s.x,s.z]; await shot('map-job'); p=s.mapPins.Lighthouse; await click(...p); await wait(800); s=await st(); check('the map opens but does not travel in a challenge',s.map===1&&dist(s,...q)<1); await key('m'); s=await until(s=>!s.menu); check('and closes again',!s.menu);
console.log(bad,'failed'); await b.close(); process.exit(bad?1:0);
