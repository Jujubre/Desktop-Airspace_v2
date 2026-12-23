// SPDX-License-Identifier: MIT
import test from 'node:test';
import assert from 'node:assert/strict';
import vm from 'node:vm';
import {readFile} from 'node:fs/promises';
const source=await readFile(new URL('../public/app.js',import.meta.url),'utf8');
const html=await readFile(new URL('../public/index.html',import.meta.url),'utf8');
const origin='https://control.example.workers.dev',id='0'.repeat(32),key='E'.repeat(43);
const initial={version:100,settings:{enabled:true,autoSwitch:true,name:'Phil',flight:'AF174',callsign:'',date:'2026-12-17'}};
const settle=()=>new Promise(resolve=>setImmediate(resolve));
function fixture(){
 const elements={};for(const match of html.matchAll(/id="([^"]+)"/g))elements[match[1]]={value:'',checked:false,hidden:false,disabled:false,textContent:'',listeners:{},classList:{toggle(){}},addEventListener(event,fn){this.listeners[event]=fn;}};
 const values=new Map(),storage={getItem:k=>values.get(k)||null,setItem:(k,v)=>values.set(k,v),removeItem:k=>values.delete(k)};
 const requests=[];let desired=structuredClone(initial),fail=false,pending=null,delay=false;let refresh;
 const location={origin,pathname:'/',hash:`#device=${id}&key=${key}`,href:`${origin}/#device=${id}&key=${key}`};
 const context={URL,URLSearchParams,JSON,Date,Error,console,location,sessionStorage:storage,localStorage:{...storage},history:{replaceState(){location.hash='';location.href=origin+'/';}},navigator:{clipboard:{async writeText(){}}},document:{getElementById:id=>elements[id]},setInterval(fn){refresh=fn;},fetch:async(url,options)=>{
  requests.push({url,options});if(options.method==='PUT'){
   if(delay)await new Promise(resolve=>{pending=resolve;});
   if(fail)return {ok:false,json:async()=>({ok:false,error:'Envoi refusé'})};
   desired={version:desired.version+1,settings:JSON.parse(options.body)};return {ok:true,json:async()=>({ok:true,desired:structuredClone(desired)})};
  }
  return {ok:true,json:async()=>({ok:true,desired:structuredClone(desired),state:null})};
 }};
 vm.runInNewContext(source,context);
 return {elements,requests,location,refresh:()=>refresh(),edit(id,value){elements[id].value=value;elements.settingsForm.listeners.input();},save:()=>elements.settingsForm.listeners.submit({preventDefault(){}}),delay(){delay=true;},release(){pending();},fail(){fail=true;},server(value){desired=value;}};
}
test('private fragment is removed and bearer never appears in request URLs',async()=>{
 const f=fixture();await settle();assert.equal(f.location.hash,'');assert.equal(f.elements.flight.value,'AF174');assert.equal(f.elements.settingsFields.disabled,false);
 assert(f.requests.every(r=>!r.url.includes(key)));assert.equal(f.requests[0].options.headers.Authorization,`Bearer ${key}`);
});
test('polling does not overwrite a draft, even when the server returns another configuration',async()=>{
 const f=fixture();await settle();f.edit('flight','AF175');f.server({...initial,version:101,settings:{...initial.settings,flight:'AF176'}});await f.refresh();
 assert.equal(f.elements.flight.value,'AF175');
});
test('editing while save is pending preserves the newer unsent edit',async()=>{
 const f=fixture();await settle();f.edit('flight','AF175');f.delay();const saving=f.save();await settle();f.edit('flight','AF176');f.release();await saving;
 assert.equal(JSON.parse(f.requests.find(r=>r.options.method==='PUT').options.body).flight,'AF175');assert.equal(f.elements.flight.value,'AF176');assert(f.elements.feedback.textContent.includes('restent'));
});
test('failed save keeps the draft available for retry',async()=>{
 const f=fixture();await settle();f.edit('name','Papa');f.fail();await f.save();assert.equal(f.elements.name.value,'Papa');assert.equal(f.elements.save.disabled,false);assert.equal(f.elements.feedback.textContent,'Envoi refusé');
});
test('eventually consistent older reads cannot replace a just-published version',async()=>{
 const f=fixture();await settle();f.edit('flight','AF175');await f.save();f.server(initial);await f.refresh();assert.equal(f.elements.flight.value,'AF175');
});
test('phone page has no external assets, inline script, personal account, or embedded access token',()=>{
 assert(!/<script[^>]*>\s*[^<\s]/.test(html));assert(!/https?:\/\//.test(html));assert(!html.includes(key));assert(html.includes('jour UTC'));assert(html.includes('lang="fr"'));
});
