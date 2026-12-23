// SPDX-License-Identifier: MIT
(()=>{
  const $=id=>document.getElementById(id);
  let access=null,desired=null,state=null,dirty=false,editSerial=0,saving=false,loaded=false;
  const storageKey='airspace-remote-access-v1';
  function parseAccess(value){
    const url=new URL(value,location.origin);
    if(url.origin!==location.origin)throw Error('Ce lien appartient à une autre installation. Ouvre-le directement dans ton navigateur.');
    const hash=new URLSearchParams(url.hash.slice(1)),device=hash.get('device'),key=hash.get('key');
    if(!/^[a-f0-9]{32}$/.test(device||'')||!/^[A-Za-z0-9_-]{43}$/.test(key||''))throw Error('Le lien privé est incomplet.');
    return {device,key};
  }
  function persist(){
    if(!access)return;
    sessionStorage.setItem(storageKey,JSON.stringify(access));
    if($('remember').checked)localStorage.setItem(storageKey,JSON.stringify(access));
    else localStorage.removeItem(storageKey);
  }
  function feedback(text,error=false){$('feedback').textContent=text;$('feedback').classList.toggle('error',error);}
  function activate(value){
    access=value;loaded=false;desired=null;state=null;dirty=false;
    $('access').hidden=true;$('control').hidden=false;$('forget').hidden=false;$('settingsFields').disabled=true;
    $('globalError').textContent='';persist();refresh();
  }
  async function request(method,settings){
    const credentials=access;
    const response=await fetch(`/api/editor/${credentials.device}/settings`,{method,cache:'no-store',headers:{Authorization:`Bearer ${credentials.key}`,...(settings?{'Content-Type':'application/json'}:{})},...(settings?{body:JSON.stringify(settings)}:{})});
    const data=await response.json();
    if(credentials!==access)throw Error('Accès fermé');
    if(!response.ok||!data.ok)throw Error(data.error||'Le relais est indisponible. Réessaie.');
    return data;
  }
  function fill(settings){
    for(const field of ['name','flight','date','callsign'])$(field).value=settings[field]||'';
    for(const field of ['enabled','autoSwitch'])$(field).checked=!!settings[field];
  }
  function renderStatus(){
    if(!desired){$('connection').textContent='Prêt pour le premier voyage';$('delivery').textContent='Choisis un nom et un vol, puis envoie les réglages.';return;}
    const acknowledged=state?.appliedVersion>=desired.version&&!state?.error;
    $('connection').textContent=acknowledged?'Réglages appliqués au radar':'Réglages enregistrés';
    const seen=state?.seenAt?Math.max(0,Math.floor((Date.now()-state.seenAt)/60000)):null;
    $('delivery').textContent=state?.error?'Le module n’a pas pu appliquer les réglages. Vérifie son panneau local.':acknowledged?`Accusé de réception du module${seen!==null?` · dernier contact ${seen<1?'à l’instant':`il y a ${seen} min`}`:''}`:'En attente du prochain contact du radar. Il peut être débranché.';
  }
  async function refresh(){
    if(!access||saving)return;
    try{
      const data=await request('GET');loaded=true;$('settingsFields').disabled=false;
      if(data.desired&&(!desired||data.desired.version>=desired.version)){
        desired=data.desired;if(!dirty)fill(desired.settings);
      }
      if(data.state&&(!state||data.state.seenAt>=state.seenAt))state=data.state;
      if(!desired&&!$('date').value)$('date').value=new Date().toISOString().slice(0,10);
      renderStatus();
    }catch(error){$('connection').textContent='Connexion au relais indisponible';$('delivery').textContent=error.message;$('settingsFields').disabled=!loaded;}
  }
  $('settingsForm').addEventListener('input',()=>{dirty=true;++editSerial;feedback('Modifications non envoyées');});
  $('settingsForm').addEventListener('submit',async event=>{
    event.preventDefault();if(saving||!access||!loaded)return;
    const serial=editSerial;
    const settings={name:$('name').value,flight:$('flight').value,date:$('date').value,callsign:$('callsign').value,enabled:$('enabled').checked,autoSwitch:$('autoSwitch').checked};
    saving=true;$('save').disabled=true;feedback('Envoi en cours…');
    try{const data=await request('PUT',settings);desired=data.desired;dirty=editSerial!==serial;if(!dirty)fill(desired.settings);feedback(dirty?'Réglages envoyés. De nouvelles modifications restent à envoyer.':'Enregistré. En attente de réception par le radar.');renderStatus();}
    catch(error){feedback(error.message,true);}
    finally{saving=false;$('save').disabled=false;}
  });
  $('accessForm').addEventListener('submit',event=>{event.preventDefault();try{activate(parseAccess($('accessLink').value));$('accessLink').value='';}catch(error){$('globalError').textContent=error.message;}});
  $('remember').addEventListener('change',persist);
  $('forget').addEventListener('click',()=>{access=null;desired=state=null;loaded=false;sessionStorage.removeItem(storageKey);localStorage.removeItem(storageKey);$('control').hidden=true;$('access').hidden=false;$('forget').hidden=true;history.replaceState(null,'',location.pathname);});
  $('copy').addEventListener('click',async()=>{if(!access)return;try{await navigator.clipboard.writeText(`${location.origin}/#device=${access.device}&key=${access.key}`);feedback('Lien privé copié. Garde-le pour toi.');}catch{feedback('La copie n’est pas disponible dans ce navigateur.',true);}});
  try{
    let initial=null;
    if(location.hash){initial=parseAccess(location.href);history.replaceState(null,'',location.pathname);}
    else{const saved=sessionStorage.getItem(storageKey)||localStorage.getItem(storageKey);if(saved){const value=JSON.parse(saved);initial=parseAccess(`${location.origin}/#device=${value.device}&key=${value.key}`);$('remember').checked=!!localStorage.getItem(storageKey);}}
    if(initial)activate(initial);else $('access').hidden=false;
  }catch(error){$('access').hidden=false;$('globalError').textContent=error.message;}
  setInterval(refresh,30000);
})();
