// SPDX-License-Identifier: MIT
import {readFile} from 'node:fs/promises';
const [pairingPath,deviceUrl]=process.argv.slice(2);
if(!pairingPath||!deviceUrl)throw Error('Usage: node tools/commission.mjs /PRIVATE/device-pairing.json http://LOCAL-DEVICE-IP');
const pair=JSON.parse(await readFile(pairingPath,'utf8'));
const url=new URL(deviceUrl);
if(url.protocol!=='http:'||url.username||url.password||url.search||url.hash||url.pathname!=='/')throw Error('Adresse HTTP locale du module requise');
const response=await fetch(`${url.origin}/api/remote/pair`,{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:new URLSearchParams(pair)});
if(!response.ok)throw Error(`Appairage refusé (${response.status})`);
const data=await response.json();if(!data.ok)throw Error('Appairage refusé');
console.log('Module appairé. Aucune clé affichée.');
if(pair.editorUrl){
 const response=await fetch(`${url.origin}/api/remote/phone-link`,{method:'POST',headers:{'Content-Type':'application/x-www-form-urlencoded'},body:new URLSearchParams({editorUrl:pair.editorUrl})});
 if(!response.ok)throw Error(`Lien QR refusé (${response.status})`);
 console.log('Lien de commande enregistré pour le QR de cet écran. Toute personne qui le scanne peut modifier le vol.');
}
