// SPDX-License-Identifier: MIT
const ID=/^[a-f0-9]{32}$/;
const TOKEN=/^[A-Za-z0-9_-]{43}$/;
const MAX_BODY=2048;
const SECURITY={
  'Cache-Control':'no-store',
  'Referrer-Policy':'no-referrer',
  'X-Content-Type-Options':'nosniff',
  'X-Frame-Options':'DENY',
  'Permissions-Policy':'camera=(), microphone=(), geolocation=()',
  'Content-Security-Policy':"default-src 'self'; script-src 'self'; style-src 'self'; img-src 'self' data:; connect-src 'self'; base-uri 'none'; frame-ancestors 'none'; form-action 'self'"
};
class HttpError extends Error { constructor(status,message){super(message);this.status=status;} }
const json=(value,status=200)=>new Response(JSON.stringify(value),{status,headers:{...SECURITY,'Content-Type':'application/json; charset=utf-8'}});
function object(value){return value!==null && typeof value==='object' && !Array.isArray(value);}
export async function hashToken(token){
  const digest=await crypto.subtle.digest('SHA-256',new TextEncoder().encode(token));
  return [...new Uint8Array(digest)].map(v=>v.toString(16).padStart(2,'0')).join('');
}
function equal(a,b){
  if(typeof a!=='string'||typeof b!=='string'||a.length!==64||b.length!==64)return false;
  let difference=0;for(let i=0;i<64;++i)difference|=a.charCodeAt(i)^b.charCodeAt(i);
  return difference===0;
}
async function bodyJson(request){
  if(!request.headers.get('Content-Type')?.toLowerCase().startsWith('application/json'))throw new HttpError(415,'JSON requis');
  if(Number(request.headers.get('Content-Length'))>MAX_BODY)throw new HttpError(413,'Requête trop volumineuse');
  const reader=request.body?.getReader();if(!reader)throw new HttpError(400,'Requête vide');
  let length=0;const chunks=[];
  while(true){const {done,value}=await reader.read();if(done)break;length+=value.length;if(length>MAX_BODY){await reader.cancel();throw new HttpError(413,'Requête trop volumineuse');}chunks.push(value);}
  const bytes=new Uint8Array(length);let offset=0;for(const chunk of chunks){bytes.set(chunk,offset);offset+=chunk.length;}
  try {const value=JSON.parse(new TextDecoder('utf-8',{fatal:true}).decode(bytes));if(!object(value))throw 0;return value;}
  catch {throw new HttpError(400,'JSON invalide');}
}
export function validateSettings(value){
  const keys=['enabled','autoSwitch','name','flight','callsign','date'];
  if(!object(value)||Object.keys(value).some(k=>!keys.includes(k))||keys.some(k=>!(k in value)))throw new HttpError(400,'Réglages de vol incomplets ou inconnus');
  if(typeof value.enabled!=='boolean'||typeof value.autoSwitch!=='boolean')throw new HttpError(400,'Activation invalide');
  if(['name','flight','callsign','date'].some(k=>typeof value[k]!=='string'))throw new HttpError(400,'Texte requis');
  const name=value.name.trim();
  if(!name||[...name].length>24||new TextEncoder().encode(name).length>48||/[\x00-\x1f\x7f]/.test(name))throw new HttpError(400,'Nom invalide (24 caractères maximum)');
  const flight=value.flight.replace(/\s/g,'').toUpperCase(),callsign=value.callsign.replace(/\s/g,'').toUpperCase();
  if((flight && !/^[A-Z0-9]{3,8}$/.test(flight))||(value.enabled&&!flight)||(callsign&&!/^[A-Z0-9]{3,8}$/.test(callsign)))throw new HttpError(400,'Numéro de vol ou indicatif invalide');
  const date=value.date;
  if(!/^20\d\d-\d\d-\d\d$/.test(date)||date<'2024-01-01'||date>'2099-12-31'||!Number.isFinite(Date.parse(date+'T00:00:00Z'))||new Date(date+'T00:00:00Z').toISOString().slice(0,10)!==date)throw new HttpError(400,'Date UTC invalide');
  return {enabled:value.enabled,autoSwitch:value.autoSwitch,name,flight,callsign,date};
}
async function authorize(request,env,id,role){
  const header=request.headers.get('Authorization')||'';
  const token=header.startsWith('Bearer ')?header.slice(7):'';
  if(!TOKEN.test(token))throw new HttpError(401,'Accès non autorisé');
  const auth=await env.CONTROL.get(`auth:${id}`,{type:'json',cacheTtl:30});
  if(!auth||!equal(await hashToken(token),auth[role+'Hash']))throw new HttpError(401,'Accès non autorisé');
}
async function api(request,env,url){
  const match=/^\/api\/(editor|device)\/([a-f0-9]{32})\/(settings|sync)$/.exec(url.pathname);
  if(!match||!ID.test(match[2]))throw new HttpError(404,'Introuvable');
  const [,role,id,action]=match;
  const origin=request.headers.get('Origin');
  if(origin&&origin!==url.origin)throw new HttpError(403,'Origine non autorisée');
  if((role==='editor'&&action!=='settings')||(role==='device'&&action!=='sync'))throw new HttpError(404,'Introuvable');
  await authorize(request,env,id,role);
  if(role==='editor'&&request.method==='GET'){
    const [desired,state]=await Promise.all([env.CONTROL.get(`config:${id}`,{type:'json',cacheTtl:30}),env.CONTROL.get(`state:${id}`,{type:'json',cacheTtl:30})]);
    return json({ok:true,desired:desired||null,state:state||null});
  }
  if(role==='editor'&&request.method==='PUT'){
    const settings=validateSettings(await bodyJson(request));
    const previous=await env.CONTROL.get(`config:${id}`,{type:'json',cacheTtl:30});
    if(previous&&Date.now()-previous.version<1500)throw new HttpError(429,'Attends deux secondes avant de modifier à nouveau');
    const version=Math.max(Date.now(),(previous?.version||0)+1);
    const desired={version,settings,updatedAt:new Date(version).toISOString()};
    await env.CONTROL.put(`config:${id}`,JSON.stringify(desired));
    return json({ok:true,desired});
  }
  if(role==='device'&&request.method==='POST'){
    const input=await bodyJson(request);
    if(Object.keys(input).some(k=>!['appliedVersion','error'].includes(k))||!Number.isSafeInteger(input.appliedVersion)||input.appliedVersion<0||!['','invalid_config','save_failed'].includes(input.error||''))throw new HttpError(400,'Accusé de réception invalide');
    const [desired,previous]=await Promise.all([env.CONTROL.get(`config:${id}`,{type:'json',cacheTtl:30}),env.CONTROL.get(`state:${id}`,{type:'json',cacheTtl:30})]);
    const now=Date.now(),error=input.error||'';
    // At most one periodic write per five minutes (288/day), plus configuration
    // acknowledgements. Polls do not write at one-minute cadence.
    if(!previous||now-previous.seenAt>=300000||input.appliedVersion>previous.appliedVersion||error!==previous.error){
      const state={seenAt:now,appliedVersion:Math.max(previous?.appliedVersion||0,input.appliedVersion),error};
      await env.CONTROL.put(`state:${id}`,JSON.stringify(state));
    }
    return json({ok:true,pollAfterSec:60,desired:desired||null});
  }
  throw new HttpError(405,'Méthode non autorisée');
}
export default {
  async fetch(request,env){
    try {
      const url=new URL(request.url);
      if(url.pathname.startsWith('/api/'))return await api(request,env,url);
      if(!['GET','HEAD'].includes(request.method))throw new HttpError(405,'Méthode non autorisée');
      if(!['/','/index.html','/style.css','/app.js','/icon.svg'].includes(url.pathname))throw new HttpError(404,'Introuvable');
      const response=await env.ASSETS.fetch(request);
      const headers=new Headers(response.headers);for(const [key,value]of Object.entries(SECURITY))headers.set(key,value);
      return new Response(response.body,{status:response.status,headers});
    }catch(error){
      if(error instanceof HttpError){const response=json({ok:false,error:error.message},error.status);if(error.status===429)response.headers.set('Retry-After','2');return response;}
      // Do not expose provider errors, authorization headers or KV identifiers.
      const response=json({ok:false,error:'Service temporairement indisponible'},503);response.headers.set('Retry-After','300');return response;
    }
  }
};
