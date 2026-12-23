"""Run the embedded production panel with a minimal DOM and controlled HTTP replies."""
from pathlib import Path
import shutil
import subprocess
import pytest


def test_follow_panel_save_and_pending_edits(tmp_path):
    node = shutil.which("node")
    if not node:
        pytest.skip("Node is required for panel behavior checks")
    source = Path(__file__).resolve().parents[1] / "include/web/SettingsPanel.inc"
    script = tmp_path / "panel-test.cjs"
    script.write_text(r'''
const fs=require('fs'),vm=require('vm'),assert=require('assert');
const source=fs.readFileSync(process.argv[2],'utf8');
const html=source.split('R"HTML(')[1].split(')HTML"')[0];
const js=html.split('<script>')[1].split('</script>')[0];
const listeners={},elements={};
for(const match of html.matchAll(/id="([^"]+)"/g)) {
  elements[match[1]]={value:'',checked:false,textContent:'',dataset:{},contains:()=>false,
    addEventListener:(name,fn)=>{listeners[name]=fn;},closest:()=>null};
}
const calls=[];
let pending=null,delaySave=false,failSave=false;
const ctx={...elements,URLSearchParams,console,Number,Math,JSON,
  window:{addEventListener:()=>{},scrollTo:()=>{}},
  document:{activeElement:null,getElementById:id=>elements[id],querySelectorAll:()=>[]},
  setInterval:()=>0,setTimeout:()=>0,clearTimeout:()=>{},
  fetch:async(url,options)=>{
    if(url==='/api/config'){
      calls.push(options.body);
      if(delaySave) await new Promise(resolve=>{pending=resolve;});
      return {status:failSave?400:200,json:async()=>failSave?{ok:false,error:'invalid date'}:{ok:true}};
    }
    return {json:async()=>({followName:'Phil',followFlight:'AC870',followDate:'2026-12-17',followAutoSwitch:true,airframesKeyConfigured:true})};
  }};
vm.createContext(ctx);vm.runInContext(js,ctx);
const settle=()=>new Promise(resolve=>setImmediate(resolve));
function edit(id,value){
  elements[id].value=value;
  listeners.input({target:{closest:selector=>selector==='#followSettings'?elements.followSettings:null}});
}
(async()=>{
  await settle();
  assert.equal(elements.followFlight.value,'AC870');
  edit('followFlight',' ac 871 '); elements.followEnabled.checked=true;
  elements.followCallsign.value=' aca871 ';
  await ctx.refresh(); // Polling cannot replace unsaved drafts.
  assert.equal(elements.followFlight.value,' ac 871 ');
  await ctx.saveFollow();
  assert.equal(calls[0].get('followFlight'),'AC871');
  assert.equal(calls[0].get('followCallsign'),'ACA871');
  assert.equal(calls[0].get('followEnabled'),'1');
  assert.equal(calls[0].get('partial'),'1');
  assert(!calls[0].has('ssid') && !calls[0].has('geoapifyApiKey'));
  assert(!calls[0].has('airframesApiKey'));
  assert.equal(vm.runInContext('followDirty',ctx),false);
  edit('followFlight','AC872'); delaySave=true;
  const saving=ctx.saveFollow();await settle();
  edit('followFlight','AC873');pending();await saving;
  assert.equal(calls[1].get('followFlight'),'AC872');
  assert.equal(elements.followFlight.value,'AC873');
  assert.equal(vm.runInContext('followDirty',ctx),true);
  assert(elements.saveMsg.textContent.includes('nouvelles modifications'));
  delaySave=false;failSave=true;
  await ctx.saveFollow();
  assert.equal(vm.runInContext('followDirty',ctx),true);
  assert(elements.saveMsg.textContent.includes('invalid date'));
  // The key has its own explicit save and never arrives in status responses.
  failSave=false;
  assert.equal(elements.airframesApiKey.value,'');
  assert(elements.airframesApiKey.placeholder.includes('Clé enregistrée'));
  elements.airframesApiKey.value='  test-only-key  ';
  await ctx.refresh();
  assert.equal(elements.airframesApiKey.value,'  test-only-key  ');
  await ctx.saveAirframesKey();
  assert.equal(calls[3].get('airframesApiKey'),'test-only-key');
  assert.equal(calls[3].get('partial'),'1');
  assert(!calls[3].has('followEnabled') && !calls[3].has('ssid'));
  assert.equal(elements.airframesApiKey.value,'');
  assert.equal(vm.runInContext('followDirty',ctx),true); // Flight draft stays unsaved.
  elements.airframesApiKey.value='new-draft';failSave=true;
  await ctx.saveAirframesKey();
  assert.equal(elements.airframesApiKey.value,'new-draft');
  failSave=false;delaySave=true;
  const savingKey=ctx.saveAirframesKey();await settle();
  elements.airframesApiKey.value='edited-during-save';pending();await savingKey;
  assert.equal(elements.airframesApiKey.value,'edited-during-save');
  delaySave=false;elements.airframesApiKey.value='';
  elements.clearAirframesApiKey.checked=true;
  await ctx.saveAirframesKey();
  assert.equal(calls.at(-1).get('clearAirframesApiKey'),'1');
  assert.equal(calls.at(-1).get('airframesApiKey'),'');
  assert.equal(elements.clearAirframesApiKey.checked,false);
})().catch(error=>{console.error(error);process.exitCode=1;});
''')
    subprocess.run([node, str(script), str(source)], check=True)
