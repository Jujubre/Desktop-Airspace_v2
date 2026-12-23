// SPDX-License-Identifier: MIT
import test from 'node:test';
import assert from 'node:assert/strict';
import {mkdtemp,readFile,stat,rm} from 'node:fs/promises';
import {tmpdir} from 'node:os';
import {join} from 'node:path';
import {fileURLToPath} from 'node:url';
import {spawnSync} from 'node:child_process';
import {hashToken} from '../src/worker.mjs';
const script=fileURLToPath(new URL('../tools/provision.mjs',import.meta.url));
test('provisioning creates distinct per-device secrets only in a private location',async()=>{
 const root=await mkdtemp(join(tmpdir(),'airspace-pair-test-'));
 try{
  const result=spawnSync(process.execPath,[script,'https://control.example.workers.dev',join(root,'pair')],{encoding:'utf8'});assert.equal(result.status,0,result.stderr);
  const access=JSON.parse(await readFile(join(root,'pair/private-access.json'),'utf8'));
  const auth=JSON.parse(await readFile(join(root,'pair/auth-record.json'),'utf8'));
  const editor=new URLSearchParams(new URL(access.editorUrl).hash.slice(1)).get('key');
  assert.notEqual(editor,access.deviceToken);assert.equal(auth.editorHash,await hashToken(editor));assert.equal(auth.deviceHash,await hashToken(access.deviceToken));
  assert(!result.stdout.includes(editor)&&!result.stdout.includes(access.deviceToken));
  assert.equal((await stat(join(root,'pair/private-access.json'))).mode&0o777,0o600);
 }finally{await rm(root,{recursive:true,force:true});}
});
test('provisioning refuses to create credentials under public source paths',()=>{
 const publicDirectory=fileURLToPath(new URL('../public/unsafe-pairing',import.meta.url));
 const result=spawnSync(process.execPath,[script,'https://control.example.workers.dev',publicDirectory],{encoding:'utf8'});assert.notEqual(result.status,0);assert(result.stderr.includes('hors dépôt'));
});
test('operator configuration and private pairing files are ignored by Git',()=>{
 const repository=fileURLToPath(new URL('../../',import.meta.url));
 for(const path of ['remote-control/wrangler.local.jsonc','remote-control/.local/private-access.json','remote-control/.dev.vars','remote-control/node_modules/example']){
  const result=spawnSync('git',['check-ignore',path],{cwd:repository,encoding:'utf8'});assert.equal(result.status,0,`${path} is not ignored`);
 }
});
