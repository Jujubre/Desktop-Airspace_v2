// SPDX-License-Identifier: MIT
import test from 'node:test';
import assert from 'node:assert/strict';
import worker,{hashToken,validateSettings} from '../src/worker.mjs';
const id='0123456789abcdef0123456789abcdef',editor='E'.repeat(43),device='D'.repeat(43);
const settings={enabled:true,autoSwitch:true,name:'Phil',flight:'AF174',callsign:'',date:'2026-12-17'};
async function fixture(){
 const values=new Map([[`auth:${id}`,{editorHash:await hashToken(editor),deviceHash:await hashToken(device)}]]),writes=[];
 const env={CONTROL:{async get(key){return values.has(key)?structuredClone(values.get(key)):null;},async put(key,value){values.set(key,JSON.parse(value));writes.push(key);}},ASSETS:{async fetch(){return new Response('<h1>Test page</h1>',{headers:{'Content-Type':'text/html'}});}}};
 async function call(role,action,method='GET',body,token=role==='editor'?editor:device,headers={}){
  const request=new Request(`https://control.example.workers.dev/api/${role}/${id}/${action}`,{method,headers:{Authorization:`Bearer ${token}`,...(body!==undefined?{'Content-Type':'application/json'}:{}),...headers},...(body!==undefined?{body:typeof body==='string'?body:JSON.stringify(body)}:{})});
  const response=await worker.fetch(request,env);return {response,data:await response.json()};
 }
 return {values,writes,env,call};
}
test('editor publishes a command, device receives it, then acknowledges the applied version',async()=>{
 const {call}=await fixture();const published=await call('editor','settings','PUT',settings);
 assert.equal(published.response.status,200);const version=published.data.desired.version;
 assert.equal(published.data.desired.settings.flight,'AF174');
 const sync=await call('device','sync','POST',{appliedVersion:0});assert.equal(sync.data.desired.version,version);assert.equal(sync.data.pollAfterSec,60);
 await call('device','sync','POST',{appliedVersion:version});
 const read=await call('editor','settings');assert.equal(read.data.state.appliedVersion,version);
});
test('device and editor credentials are not interchangeable',async()=>{
 const {call}=await fixture();assert.equal((await call('editor','settings','GET',undefined,device)).response.status,401);
 assert.equal((await call('device','sync','POST',{appliedVersion:0},editor)).response.status,401);
 assert.equal((await call('editor','settings','GET',undefined,'not-a-token')).response.status,401);
});
test('a device can neither change settings nor choose arbitrary KV keys',async()=>{
 const {call,writes}=await fixture();assert.equal((await call('device','settings','PUT',settings)).response.status,404);
 assert.equal((await call('device','sync','POST',{appliedVersion:0,wifiPassword:'forbidden'})).response.status,400);
 assert.deepEqual(writes,[]);
});
test('rejects foreign browser origins, wrong methods, unknown paths and injected settings',async()=>{
 const {call,env}=await fixture();assert.equal((await call('editor','settings','PUT',settings,editor,{Origin:'https://other.example'})).response.status,403);
 assert.equal((await call('editor','settings','DELETE')).response.status,405);
 assert.equal((await call('editor','settings','PUT',{...settings,wifiSsid:'forbidden'})).response.status,400);
 assert.equal((await worker.fetch(new Request('https://control.example.workers.dev/.local/private-access.json'),env)).status,404);
});
test('validates dates, lengths, booleans, Unicode names and exact flight identifiers',()=>{
 assert.equal(validateSettings({...settings,name:'François',flight:' af 174 '}).flight,'AF174');
 assert.equal(validateSettings({...settings,date:'2028-02-29'}).date,'2028-02-29');
 for(const change of [{date:'2026-02-29'},{date:'2026-13-01'},{name:'a'.repeat(25)},{name:'😀'.repeat(20)},{enabled:'true'},{flight:'AF174/../'},{name:'Phil\nAdmin'}])assert.throws(()=>validateSettings({...settings,...change}));
});
test('malformed and oversized bodies cannot publish a partial command',async()=>{
 const {call,writes}=await fixture();assert.equal((await call('editor','settings','PUT','{')).response.status,400);
 assert.equal((await call('editor','settings','PUT','x'.repeat(2050))).response.status,413);
 assert.deepEqual(writes,[]);
});
test('steady one-minute device polling writes only once per five minutes',async()=>{
 const {call,writes}=await fixture();const original=Date.now;let now=1800000000000;Date.now=()=>now;
 try {for(let i=0;i<11;++i){await call('device','sync','POST',{appliedVersion:0});now+=60000;}}
 finally{Date.now=original;}
 assert.equal(writes.length,3);assert(writes.every(k=>k===`state:${id}`));
});
test('a rapid repeat edit is refused without losing the saved configuration',async()=>{
 const {call}=await fixture();await call('editor','settings','PUT',settings);
 const response=await call('editor','settings','PUT',{...settings,flight:'AF175'});assert.equal(response.response.status,429);
 assert.equal((await call('editor','settings')).data.desired.settings.flight,'AF174');
});
test('storage failure reveals no credentials and requests a delayed retry',async()=>{
 const {env}=await fixture();env.CONTROL.get=async()=>{throw Error('secret storage identity');};
 const response=await worker.fetch(new Request(`https://control.example.workers.dev/api/editor/${id}/settings`,{headers:{Authorization:`Bearer ${editor}`}}),env);
 assert.equal(response.status,503);assert.equal(response.headers.get('Retry-After'),'300');assert(!(await response.text()).includes('secret storage'));
});
test('page and API use no-store, CSP, no referrer and no CORS wildcard',async()=>{
 const {call,env}=await fixture();const api=(await call('editor','settings')).response;
 const page=await worker.fetch(new Request('https://control.example.workers.dev/'),env);
 for(const response of [api,page]){assert.equal(response.headers.get('Cache-Control'),'no-store');assert.equal(response.headers.get('Referrer-Policy'),'no-referrer');assert.equal(response.headers.get('Access-Control-Allow-Origin'),null);assert(response.headers.get('Content-Security-Policy').includes("frame-ancestors 'none'"));}
});
