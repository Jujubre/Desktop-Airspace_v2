// Exercises the actual embedded panel in a real browser with isolated API data.
// AIRSPACE_PLAYWRIGHT_MODULE may point to an external Playwright installation.
import {readFileSync,mkdirSync,writeFileSync} from 'node:fs';
import {createServer} from 'node:http';
import {resolve} from 'node:path';
import assert from 'node:assert/strict';

const {chromium}=await import(process.env.AIRSPACE_PLAYWRIGHT_MODULE||'playwright');
const root=resolve(import.meta.dirname,'../..');
const output=resolve(process.argv[2]||'/tmp/airspace-panel-browser');mkdirSync(output,{recursive:true});
const html=readFileSync(resolve(root,'firmware/include/web/SettingsPanel.inc'),'utf8').split('R"HTML(')[1].split(')HTML"')[0];
const server=createServer((req,res)=>{res.writeHead(200,{'Content-Type':'text/html; charset=utf-8'});res.end(html);});
await new Promise(resolve=>server.listen(0,'127.0.0.1',resolve));
const origin='http://127.0.0.1:'+server.address().port;
const browser=await chromium.launch({headless:true,executablePath:process.env.AIRSPACE_CHROME||'/Applications/Google Chrome.app/Contents/MacOS/Google Chrome'});
const passed=[];
async function fixture(fresh=false,width=390){
  const context=await browser.newContext({viewport:{width,height:844},locale:'fr-FR'});
  const page=await context.newPage(),calls=[],errors=[];
  const state={setupApActive:fresh,setupIp:fresh?"192.168.4.1":"",wifiConnected:!fresh,wifiSsid:fresh?'':'Home',connectedSsid:fresh?'':'Home',setupCompleted:!fresh,
    locationConfigured:!fresh,homeLat:48.85,homeLon:2.35,locationName:fresh?'':'Maison',timeZone:'Europe/Paris',
    geoapifyKeyConfigured:false,airframesKeyConfigured:false,followEnabled:false,followAutoSwitch:true,followName:'Phil',
    followFlight:'AC870',followDate:'2026-12-21',followCallsign:'',rangeNm:20,mapStyle:'dark_matter',mapBrightness:100,
    brightness:210,aircraftLabelMode:'full',units:'nm',providerMode:'auto',trailsEnabled:true,airportsEnabled:true,
    remote:{paired:false,message:'Non associé'},map:{status:'Carte en mémoire'},version:'test'};
  const control={failNext:false,delayNext:0,offline:false};
  page.on('pageerror',error=>errors.push(error.message));
  await page.route('**/api/**',async route=>{
    const req=route.request(),path=new URL(req.url()).pathname;
    if(control.offline){await route.abort();return;}
    if(path==='/api/config'&&req.method()==='POST'){
      const params=new URLSearchParams(req.postData());calls.push(Object.fromEntries(params));
      const delay=control.delayNext;control.delayNext=0;
      if(delay)await new Promise(resolve=>setTimeout(resolve,delay));
      if(control.failNext){control.failNext=false;await route.fulfill({status:400,json:{ok:false,error:'Échec simulé'}});return;}
      for(const [key,value] of params){
        if(['partial','mapEnabled','password','wifiUpdate','clearAirframesApiKey','clearGeoapifyApiKey','airframesApiKey','geoapifyApiKey'].includes(key))continue;
        if(key==='lat'){state.homeLat=Number(value);continue;}if(key==='lon'){state.homeLon=Number(value);continue;}
        if(key==='name'){state.locationName=value;continue;}if(key==='timezone'){state.timeZone=value;continue;}
        if(key==='locationConfirmed'){state.locationConfigured=true;continue;}
        if(key==='ssid'){state.wifiSsid=value;state.connectedSsid=value;state.wifiConnected=true;continue;}
        state[key]=typeof state[key]==='boolean'?value==='1':value;
      }
      if(params.get('airframesApiKey'))state.airframesKeyConfigured=true;
      if(params.get('geoapifyApiKey'))state.geoapifyKeyConfigured=true;
      if(params.has('clearAirframesApiKey'))state.airframesKeyConfigured=false;
      if(params.has('clearGeoapifyApiKey'))state.geoapifyKeyConfigured=false;
      await route.fulfill({json:{ok:true}});return;
    }
    if(path==='/api/wifi/scan'){await route.fulfill({json:{networks:[{ssid:'Home',secure:true,rssi:-45}]}});return;}
    await route.fulfill({json:state});
  });
  await page.goto(origin);await page.waitForFunction(()=>typeof latestStatus!=='undefined'&&latestStatus!==null);
  return {page,context,state,calls,errors,control};
}
async function refresh(f){await f.page.evaluate(()=>refresh());}
async function expectDisabled(page,selector,value=true){assert.equal(await page.locator(selector).isDisabled(),value,selector);}
async function noOverflow(page){assert(await page.evaluate(()=>document.documentElement.scrollWidth<=innerWidth),'horizontal overflow');}
try{
  {
    const f=await fixture(false,1100),{page}=f;
    assert(await page.locator('#home').isVisible());assert(!(await page.locator('#wizardPanel').isVisible()));
    const ids=await page.locator('[id]').evaluateAll(nodes=>nodes.map(n=>n.id));assert.equal(new Set(ids).size,ids.length);
    for(const section of ['network','radar','maps','flight','display','device','home']){
      await page.locator('.tab[data-page="'+section+'"]').click();
      assert(await page.locator('#'+section).isVisible());
      assert.equal(await page.locator('.page.active').count(),1);await noOverflow(page);
    }
    assert.equal(await page.locator('#otaForm').locator('xpath=ancestor::form').count(),0);
    await page.screenshot({path:resolve(output,'overview-desktop.png'),fullPage:true});
    assert.deepEqual(f.errors,[]);passed.push('existing device overview, seven sections, unique controls, valid forms');await f.context.close();
  }
  {
    const f=await fixture(),{page}=f;
    await page.goto(origin+'/#followSettings');await page.waitForFunction(()=>latestStatus!==null);
    assert(await page.locator('#flight').isVisible());await expectDisabled(page,'#followFlight');
    assert(await page.locator('#airframesSettings').isVisible());
    assert(await page.locator('#airframesSettings').evaluate(a=>a.compareDocumentPosition(document.getElementById('followSettings'))&Node.DOCUMENT_POSITION_FOLLOWING));
    assert.equal(f.calls.length,0);await page.evaluate(()=>saveFollow());assert.equal(f.calls.length,0);
    await page.locator('#airframesApiKey').fill('test-only-key');await page.locator('#airframesSettings button').first().click();
    await page.waitForFunction(()=>latestStatus.airframesKeyConfigured&&airframesApiKey.value==='');
    await expectDisabled(page,'#followFlight',false);
    await page.locator('#followFlight').fill(' AC 871 ');await page.locator('#followEnabled').check();await page.locator('#saveFollowButton').click();
    await page.waitForFunction(()=>!followDirty);assert.equal(f.calls.at(-1).followFlight,'AC871');
    assert(!('airframesApiKey' in f.calls.at(-1)));assert(!('ssid' in f.calls.at(-1)));
    await page.locator('#airframesSettings details').last().locator('summary').click();await page.locator('#clearAirframesApiKey').check();
    await page.locator('#airframesSettings button').first().click();await page.waitForFunction(()=>!latestStatus.airframesKeyConfigured);
    await expectDisabled(page,'#followFlight');assert.equal(f.state.followFlight,'AC871');
    await page.locator('#airframesSettings details').first().locator('summary').click();
    await noOverflow(page);await page.screenshot({path:resolve(output,'flight-mobile.png'),fullPage:true});
    assert.deepEqual(f.errors,[]);passed.push('legacy deep link, prerequisite lock, key save, flight save, key removal');await f.context.close();
  }
  {
    const f=await fixture(true),{page,context}=f;
    const local='http://192.168.1.42';
    if(!process.env.AIRSPACE_LIVE_LOCATION){
      const files=resolve(root,'tools/phone-location');
      await context.route('https://pbouffaut.github.io/airspace-position/',r=>r.fulfill({path:resolve(files,'index.html')}));
      await context.route('https://pbouffaut.github.io/airspace-position/position.js',r=>r.fulfill({path:resolve(files,'position.js')}));
    }
    await context.route(local+'/',r=>r.fulfill({contentType:'text/html; charset=utf-8',body:html}));
    await context.grantPermissions(['geolocation'],{origin:'https://pbouffaut.github.io'});
    await context.setGeolocation({latitude:45.5017,longitude:-73.5673});
    Object.assign(f.state,{wifiConnected:true,wifiSsid:'Home',connectedSsid:'Home',setupApActive:false});
    await page.goto(local);
    await page.waitForFunction(()=>wizardStep===1);
    const opened=page.waitForEvent('popup',{timeout:6000});
    await page.getByRole('button',{name:'Partager ma position'}).click();
    const popup=await opened;
    await popup.locator('#locate').click({timeout:5000});
    await page.waitForFunction(()=>lat.value==='45.501700',{},{timeout:6000});
    assert.equal(await page.locator('#lon').inputValue(),'-73.567300');
    assert(!f.state.locationConfigured && !f.calls.length);
    assert.deepEqual(f.errors,[]);passed.push('HTTPS location return without automatic save');await context.close();
  }
  {
    const f=await fixture(true),{page}=f;
    await page.waitForFunction(()=>wizardActive);await expectDisabled(page,'#wizardNext');
    await page.evaluate(()=>wizardStorage(5));
    await page.reload();await page.waitForFunction(()=>wizardActive&&wizardStep===0);
    assert.equal(await page.locator('#wizardProgress').count(),0);
    assert.equal(await page.locator('.page>section:visible').count(),1);
    assert(!await page.locator('#wizardFooter').isVisible());
    await page.screenshot({path:resolve(output,'assistant-mobile.png'),fullPage:true});
    await page.locator('#ssid').fill('Home');await page.locator('#password').fill('test-only-password');
    await page.locator('#wifiNext').click();
    assert(await page.locator('#wifiHandoff').isVisible());
    assert(!await page.locator('#wifiSettings').isVisible());
    assert.match(await page.locator('#handoffHint').innerText(),/va se couper/);
    assert.equal(f.calls.length,0);
    await page.screenshot({path:resolve(output,'warning-mobile.png'),fullPage:true});
    await page.locator('#editWifi').click();assert.equal(f.calls.length,0);
    await page.locator('#wifiNext').click();
    await page.locator('#confirmWifi').click();
    await page.waitForFunction(()=>!wizardNext.disabled);
    assert.equal(f.calls.length,1);
    assert(!await page.locator('#radarLink').isVisible());
    assert.match(await page.locator('#qrHelp').innerText(),/nouveau QR code/);
    await page.screenshot({path:resolve(output,'handoff-mobile.png'),fullPage:true});
    f.state.stationIp='192.168.4.1';await refresh(f);
    assert(!await page.locator('#radarLink').isVisible());
    f.state.stationIp='192.168.1.42';f.state.connectedSsid='Other';await refresh(f);
    assert(!await page.locator('#radarLink').isVisible());
    f.state.connectedSsid='Home';
    await page.locator('#homeAddress').filter({hasText:'http://192.168.1.42/'}).waitFor({timeout:3200});
    assert(!await page.locator('#radarLink').isVisible());
    assert.equal(await page.locator('#homeAddress').getAttribute('href'),'http://192.168.1.42/');
    assert.equal(await page.locator('#homeAddress').getAttribute('target'),'_blank');
    f.control.offline=true;await refresh(f);
    assert(await page.locator('#homeAddress').isVisible());await noOverflow(page);
    await page.screenshot({path:resolve(output,'continue-mobile.png'),fullPage:true});
    f.control.offline=false;f.state.setupApActive=false;f.state.setupIp='';
    // The home IP opens a new origin without the hotspot tab's session storage.
    await page.evaluate(()=>sessionStorage.clear());
    await page.reload();await page.waitForFunction(()=>wizardActive&&wizardStep===1);
    assert(await page.locator('#locationSettings').isVisible());await expectDisabled(page,'#wizardNext');
    assert.equal(await page.locator('.page>section:visible').count(),1);
    await page.screenshot({path:resolve(output,'location-mobile.png'),fullPage:true});
    const share=page.getByRole('button',{name:'Partager ma position'});
    await page.evaluate(()=>Object.defineProperty(window,'isSecureContext',{value:false,configurable:true}));
    await share.click();
    await page.locator('#coordinates').fill('91, 181');
    assert.match(await page.locator('#locationHelp').innerText(),/Collez la latitude/);
    for(const value of ['45.5017, -73.5673','(45.5017, −73.5673)','45,5017° N\n73,5673° O','https://maps.apple.com/?ll=45.5017%2C-73.5673']){
      await page.locator('#coordinates').fill(value);
      await refresh(f);
      assert.equal(await page.locator('#lat').inputValue(),'45.5017');
      assert.equal(await page.locator('#lon').inputValue(),'-73.5673');
    }
    assert.equal(await page.locator('#lat').inputValue(),'45.5017');
    assert.equal(await page.locator('#lon').inputValue(),'-73.5673');
    await page.locator('#lat').evaluate(el=>{
      const data=new DataTransfer();
      data.setData('text/plain','45° 30′ 0″ N, 73° 30′ 0″ O');
      el.dispatchEvent(new ClipboardEvent('paste',{clipboardData:data,cancelable:true}));
    });
    assert.equal(await page.locator('#lat').inputValue(),'45.5');
    assert.equal(await page.locator('#lon').inputValue(),'-73.5');
    await page.evaluate(()=>{
      Object.defineProperty(window,"isSecureContext",{value:true,configurable:true});
      Object.defineProperty(navigator,'geolocation',{value:{getCurrentPosition:cb=>cb({coords:{latitude:48.8566,longitude:2.3522}})}});
    });
    await share.click();
    assert.equal(await page.locator('#lat').inputValue(),'48.856600');
    assert.equal(await page.locator('#lon').inputValue(),'2.352200');
    assert(!f.state.locationConfigured);
    await page.locator('#lat').fill('');await page.locator('#locationSettings button').last().click();
    assert(!(await page.locator('#saveMsg').innerText()).includes('enregistré'));assert(!f.state.locationConfigured);
    await page.locator('#lat').fill('48,8566');await page.locator('#lon').fill('2.3522');await page.locator('#timezone').fill('Europe/Paris');
    await page.locator('#locationLabel').fill('Maison');await page.locator('#locationSettings button').last().click();
    await page.waitForFunction(()=>!wizardNext.disabled);assert(f.state.locationConfigured);
    await page.locator('#wizardNext').click();assert(await page.locator('#mapKeySettings').isVisible());
    await page.reload();await page.waitForFunction(()=>wizardActive&&wizardStep===2);
    assert(await page.locator('#mapKeySettings').isVisible());
    await page.locator('#wizardSkip').click();assert(await page.locator('#airframesSettings').isVisible());
    await page.locator('#wizardSkip').click();assert(await page.locator('#wizardReview').isVisible());
    assert(!(await page.locator('#followSettings').isVisible()));
    f.control.failNext=true;await page.locator('#wizardNext').click();
    await page.waitForFunction(()=>!wizardBusy);assert(!f.state.setupCompleted);assert(await page.locator('#wizardPanel').isVisible());
    await page.locator('#wizardNext').click();await page.waitForFunction(()=>!wizardActive);
    assert(f.state.setupCompleted);assert(!f.state.airframesKeyConfigured&&!f.state.geoapifyKeyConfigured);
    await page.reload();await page.waitForFunction(()=>latestStatus!==null);assert(!(await page.locator('#wizardPanel').isVisible()));
    await noOverflow(page);assert.deepEqual(f.errors,[]);passed.push('first-run wizard, required Wi-Fi/location, optional services, persistent completion');await f.context.close();
  }
  {
    const f=await fixture(),{page}=f;
    await page.locator('.tab[data-page="network"]').click();await page.locator('#wifiSettings button').last().click();
    await page.waitForFunction(()=>saveMsg.textContent.includes('Wi-Fi enregistré'));
    assert(!('password' in f.calls.at(-1)));assert(!('wifiUpdate' in f.calls.at(-1)));
    await page.locator('#ssid').fill('Another network');const before=f.calls.length;
    await page.locator('#wifiSettings button').last().click();assert.equal(f.calls.length,before);
    await page.locator('#wifiOpenNetwork').check();await page.locator('#wifiSettings button').last().click();
    await page.waitForFunction(()=>latestStatus.wifiSsid==='Another network');assert.equal(f.calls.at(-1).password,'');assert.equal(f.calls.at(-1).wifiUpdate,'1');
    assert.deepEqual(f.errors,[]);passed.push('blank Wi-Fi password preserves saved secret; explicit open network required');await f.context.close();
  }
  {
    const f=await fixture(),{page}=f;
    await page.locator('.tab[data-page="radar"]').click();await page.locator('#radarAdvanced summary').click();
    await page.locator('#trailsEnabled').uncheck();await page.waitForFunction(()=>!panelDirty);
    const update=f.calls.at(-1);assert.equal(update.trailsEnabled,'0');assert.equal(update.partial,'1');
    assert(!('followEnabled' in update)&&!('ssid' in update)&&!('geoapifyApiKey' in update)&&!('brightness' in update));
    await page.locator('.tab[data-page="display"]').click();
    await page.locator('#brightness').fill('180');await page.waitForFunction(()=>!panelDirty);
    assert.equal(f.calls.at(-1).brightness,'180');assert(!('trailsEnabled' in f.calls.at(-1)));
    assert.equal(f.state.trailsEnabled,false);
    f.control.delayNext=500;
    const count=f.calls.length;await page.locator('#brightness').fill('120');
    await page.waitForFunction(()=>savingSettings);
    await page.locator('#brightness').fill('170');
    await page.locator('.tab[data-page="radar"]').click();await page.locator('#rangeNm').fill('80');
    await page.waitForFunction(()=>!panelDirty&&!savingSettings);
    assert.equal(f.state.brightness,'170');assert.equal(f.state.rangeNm,'80');assert(f.calls.length>=count+3);
    f.control.failNext=true;await page.locator('#rangeNm').fill('90');
    await page.waitForFunction(()=>!savingSettings&&!retrySettings.hidden);
    assert.equal(f.state.rangeNm,'80');await page.getByRole('button',{name:'Réessayer l’enregistrement'}).click();
    await page.waitForFunction(()=>!panelDirty&&retrySettings.hidden);assert.equal(f.state.rangeNm,'90');
    assert.deepEqual(f.errors,[]);passed.push('section-only autosave, checkbox off, concurrent edits queued, explicit retry');await f.context.close();
  }
  {
    const f=await fixture(),{page}=f;
    await page.locator('.tab[data-page="flight"]').click();f.control.failNext=true;
    await page.locator('#airframesApiKey').fill('draft-key');await page.locator('#airframesSettings button').first().click();
    await page.waitForFunction(()=>saveMsg.textContent.includes('Échec simulé'));assert.equal(await page.locator('#airframesApiKey').inputValue(),'draft-key');
    f.control.delayNext=400;await page.locator('#airframesSettings button').first().click();
    await page.locator('#airframesApiKey').fill('newer-draft');await page.waitForFunction(()=>latestStatus.airframesKeyConfigured);
    assert.equal(await page.locator('#airframesApiKey').inputValue(),'newer-draft');
    await page.locator('.tab[data-page="maps"]').click();await expectDisabled(page,'#mapStyle');
    await page.locator('#geoapifyApiKey').fill('test-only-map-key');await page.locator('#mapKeySettings button').first().click();
    await page.waitForFunction(()=>latestStatus.geoapifyKeyConfigured&&geoapifyApiKey.value==='');await expectDisabled(page,'#mapStyle',false);
    assert.deepEqual(f.errors,[]);passed.push('failed saves and concurrent key edits preserved; independent map prerequisite');await f.context.close();
  }
  {
    const f=await fixture(true,360),{page}=f;
    await page.locator('#ssidSelect').selectOption('Home');
    assert(!await page.locator('#ssid').isVisible());
    await page.locator('#password').fill('test-only-password');
    f.control.failNext=true;
    await page.locator('#wifiNext').click();await page.locator('#confirmWifi').click();
    await page.waitForFunction(()=>saveMsg.textContent.includes('Échec'));
    assert(await page.locator('#wifiSettings').isVisible());
    assert(!await page.locator('#wifiHandoff').isVisible());
    f.control.offline=true;
    await page.locator('#wifiNext').click();await page.locator('#confirmWifi').click();
    await refresh(f);
    assert(await page.locator('#wifiHandoff').isVisible());
    assert.match(await page.locator('#qrHelp').innerText(),/nouveau QR code/);
    assert.equal(await page.locator('#homeNetwork').innerText(),'Home');
    assert(!await page.locator('#radarLink').isVisible());
    assert(!await page.locator('#saveMsg').isVisible());
    await page.locator('#handoffTitle').filter({hasText:'Scannez le nouveau QR code'}).waitFor({timeout:13000});
    assert(!await page.locator('#radarLink').isVisible());
    await page.screenshot({path:resolve(output,'qr-mobile.png'),fullPage:true});
    await noOverflow(page);
    await page.locator('#editWifi').click();
    assert(await page.locator('#wifiSettings').isVisible());
    assert.deepEqual(f.errors,[]);passed.push('Wi-Fi validation, immediate disconnect, persistent QR instructions and retry');await f.context.close();
  }
  {
    const f=await fixture(true),{page}=f;await page.waitForFunction(()=>wizardActive);
    f.control.offline=true;await refresh(f);await expectDisabled(page,'#wizardNext');
    assert((await page.locator('#wizardHint').innerText()).includes('perdue'));
    f.control.offline=false;await refresh(f);
    await page.getByRole('button',{name:'Reprendre plus tard'}).click();assert(!(await page.locator('#wizardPanel').isVisible()));
    await refresh(f);assert(!(await page.locator('#wizardPanel').isVisible()));
    await page.getByRole('button',{name:'Ouvrir l’assistant de configuration'}).click();assert(await page.locator('#wizardPanel').isVisible());
    assert.deepEqual(f.errors,[]);passed.push('offline gates, dismiss and relaunch assistant');await f.context.close();
  }
  writeFileSync(resolve(output,'browser-report.json'),JSON.stringify({result:'PASS',scenarios:passed,realBrowser:'Chrome',viewports:[390,1100]},null,2));
  console.log(JSON.stringify({result:'PASS',scenarios:passed,artifacts:output},null,2));
}finally{await browser.close();await new Promise(resolve=>server.close(resolve));}
