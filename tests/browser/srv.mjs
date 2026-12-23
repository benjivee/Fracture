import http from 'http'; import fs from 'fs';
// like an artifact page: own scripts only, no requests anywhere, inside a sandboxed frame
const csp="default-src 'none'; script-src 'unsafe-inline' 'wasm-unsafe-eval'; style-src 'unsafe-inline'; img-src data: blob:; connect-src 'none'";
http.createServer((q,r)=>{ if(q.url==='/frame'){r.setHeader('content-type','text/html');r.end('<body style="margin:0"><iframe id=f src="/game" sandbox="allow-scripts allow-pointer-lock" allow="fullscreen" style="border:0;width:100vw;height:100vh"></iframe>');return;}
 if(q.url==='/favicon.ico'){r.statusCode=404;r.end();return}
 r.setHeader('content-type','text/html');r.setHeader('content-security-policy',csp);r.end(fs.readFileSync(process.env.FRACTURE_PAGE||'build-web/index.html'));}).listen(8123);
