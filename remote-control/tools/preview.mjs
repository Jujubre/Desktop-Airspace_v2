// SPDX-License-Identifier: MIT
// Local preview of the real Worker; demo credentials/data exist only in RAM.
import {createServer} from 'node:http';
import {readFile} from 'node:fs/promises';
import {fileURLToPath} from 'node:url';
import {randomBytes} from 'node:crypto';
import worker,{hashToken} from '../src/worker.mjs';
const port=Number(process.env.PORT||8787),id='0123456789abcdef0123456789abcdef';
const token=randomBytes(32).toString('base64url');
const records=new Map([[`auth:${id}`,JSON.stringify({editorHash:await hashToken(token),deviceHash:await hashToken(randomBytes(32).toString('base64url'))})],[`config:${id}`,JSON.stringify({version:1,settings:{enabled:true,autoSwitch:true,name:'Phil',flight:'AF174',callsign:'',date:'2026-12-17'},updatedAt:'2026-12-17T00:00:00Z'})]]);
const env={CONTROL:{async get(key){const value=records.get(key);return value?JSON.parse(value):null;},async put(key,value){records.set(key,value);}},ASSETS:{async fetch(request){const path=new URL(request.url).pathname;const filename=path==='/'?'index.html':path.slice(1);try{const bytes=await readFile(fileURLToPath(new URL(`../public/${filename}`,import.meta.url)));return new Response(bytes,{headers:{'Content-Type':filename.endsWith('.html')?'text/html; charset=utf-8':filename.endsWith('.css')?'text/css':filename.endsWith('.svg')?'image/svg+xml':'text/javascript'}});}catch{return new Response('Not found',{status:404});}}}};
createServer(async(req,res)=>{try{const body=[];for await(const chunk of req)body.push(chunk);const request=new Request(`http://127.0.0.1:${port}${req.url}`,{method:req.method,headers:req.headers,...(['GET','HEAD'].includes(req.method)?{}:{body:Buffer.concat(body),duplex:'half'})});const response=await worker.fetch(request,env);res.writeHead(response.status,Object.fromEntries(response.headers));res.end(Buffer.from(await response.arrayBuffer()));}catch{res.writeHead(500);res.end('Preview error');}}).listen(port,'127.0.0.1',()=>{
 console.log(`Local preview: http://127.0.0.1:${port}/#device=${id}&key=${token}`);
 console.log('Démonstration locale uniquement. Aucune donnée envoyée à Cloudflare.');
});
