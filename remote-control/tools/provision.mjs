// SPDX-License-Identifier: MIT
// Local provisioning only. No operator identity or credentials enter the source.
import {randomBytes} from 'node:crypto';
import {mkdir,writeFile} from 'node:fs/promises';
import {resolve,join,relative} from 'node:path';
import {fileURLToPath} from 'node:url';
import {hashToken} from '../src/worker.mjs';
const [originArg,directoryArg]=process.argv.slice(2);
if(!originArg||!directoryArg)throw Error('Usage: node tools/provision.mjs https://YOUR-WORKER.YOUR-SUBDOMAIN.workers.dev /PRIVATE/OUTPUT/DIRECTORY');
const url=new URL(originArg);
if(url.protocol!=='https:'||url.pathname!=='/'||url.search||url.hash||url.username||url.password||url.port||!url.hostname.endsWith('.workers.dev'))throw Error('Une origine HTTPS workers.dev est requise');
const directory=resolve(directoryArg);
const repository=fileURLToPath(new URL('../../',import.meta.url));
const local=fileURLToPath(new URL('../.local/',import.meta.url));
const inRepository=!relative(repository,directory).startsWith('..');
const inPrivateLocal=!relative(local,directory).startsWith('..');
if(inRepository&&!inPrivateLocal)throw Error('Utiliser un dossier privé hors dépôt ou remote-control/.local/. Aucun secret ne doit être créé dans les sources publiques.');
await mkdir(directory,{recursive:true,mode:0o700});
const id=randomBytes(16).toString('hex'),editorToken=randomBytes(32).toString('base64url'),deviceToken=randomBytes(32).toString('base64url');
const auth={editorHash:await hashToken(editorToken),deviceHash:await hashToken(deviceToken)};
const pairing={relayUrl:url.origin,deviceId:id,deviceToken};
const privateAccess={...pairing,editorUrl:`${url.origin}/#device=${id}&key=${editorToken}`};
await writeFile(join(directory,'auth-record.json'),JSON.stringify(auth),{mode:0o600,flag:'wx'});
await writeFile(join(directory,'device-pairing.json'),JSON.stringify(pairing),{mode:0o600,flag:'wx'});
await writeFile(join(directory,'private-access.json'),JSON.stringify(privateAccess,null,2),{mode:0o600,flag:'wx'});
await writeFile(join(directory,'kv-auth-key.txt'),`auth:${id}`,{mode:0o600,flag:'wx'});
// Values remain in private files. Only their paths are printed.
console.log(`Fichiers privés créés dans ${directory}. Importer auth-record.json dans KV avec la clé de kv-auth-key.txt.`);
