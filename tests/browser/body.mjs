// The character, close up, without words on the screen: node body.mjs back|front|side
import {open,ready} from './lib.mjs'; const wait=ms=>new Promise(r=>setTimeout(r,ms)), what=process.argv[2]||'back';
const {b,g}=await open(undefined,900,900); g.removeAllListeners('console'); await ready(g); await g.evaluate(()=>localStorage.setItem('fracture-settings','render_scale 1\nauto_scale 0\nfov 55\nmsaa 4\nweather 0\n')); await g.reload(); await ready(g); await g.click('#go'); await wait(800);
const go=async n=>{ await g.evaluate(n=>{Module.ccall('fr_scene',null,['string'],[n]); Module._fr_unfreeze();},n); await wait(900); }, shot=n=>g.screenshot({path:'b-'+what+'-'+n+'.png'}), key=async k=>{ await g.keyboard.press(k,{delay:150}); await wait(900); };
await go(process.argv[3]||'spot 116 0.2 32.5 -1.2 -0.12'); await go('bare'); await go(process.argv[3]||'spot 116 0.2 32.5 -1.2 -0.12'); await key('c'); if(what==='front') await key('c');
if(what!=='tool') { await key('1'); } await shot('stand');
await g.keyboard.down('w'); await wait(1400); await shot('walk'); await g.keyboard.down('Shift'); await wait(1500); await shot('run'); await g.keyboard.up('Shift'); await g.keyboard.up('w'); await wait(700);
await key('ControlLeft'); await shot('crouch'); await b.close();
