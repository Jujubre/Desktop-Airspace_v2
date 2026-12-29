const sender=window.opener;
const info=document.getElementById('info');
const locate=document.getElementById('locate');
const origin=location.hash.slice(1);
history.replaceState(null,'',location.pathname);
const local=/^http:\/\/(10\.\d+|192\.168|172\.(?:1[6-9]|2\d|3[01]))\.\d+\.\d+$/.test(origin);
if(sender && window.top===window && local && origin.split('.').slice(1).every(n=>Number(n)<=255)){
  info.textContent='Si vous êtes près du radar, autorisez le partage avec '+origin+'.';
  locate.disabled=false;
  locate.onclick=()=>{
    locate.disabled=true;
    info.textContent='Recherche de votre position…';
    navigator.geolocation.getCurrentPosition(({coords})=>{
      sender.postMessage({type:'radar-position',lat:coords.latitude,lon:coords.longitude},origin);
      info.textContent='Retournez à la page du radar pour vérifier la position.';
    },error=>{
      info.textContent=error.code===1?'Accès refusé. Autorisez la localisation dans Safari ou revenez au radar pour saisir le lieu.':'Position indisponible. Réessayez ou revenez au radar.';
      locate.disabled=false;
    },{timeout:12000,maximumAge:60000});
  };
  window.addEventListener('message',event=>{
    if(event.origin===origin && event.source===sender && event.data==='position-received') window.close();
  });
}
