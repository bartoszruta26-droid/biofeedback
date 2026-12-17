/* SPDX-License-Identifier: MIT */
const assert=require('node:assert/strict');
const {test}=require('node:test');
const {createApiClient}=require('./api-client.js');

test('an unmet write precondition remains distinct from a failed precondition and does not trigger a rewrite',async()=>{
 const calls=[];
 const api=createApiClient({fetchImpl:async (_path, options)=>{
  const method=options.method??'GET';
  calls.push(method);
  if(method==='PUT')return {ok:false,status:428,text:async()=>JSON.stringify({message:'Fikcyjny warunek wymagany'})};
  return {ok:true,status:200,text:async()=>JSON.stringify({label:'Zapisany przykład'})};
 }});
 await assert.rejects(api.updateResource('game-results','fixture',3,{label:'Nowy przykład'}),
  e=>e.status===428 && e.message==='Fikcyjny warunek wymagany');
 assert.deepEqual(calls,['PUT']);
 assert.deepEqual(await api.getResource('game-results','fixture'),{label:'Zapisany przykład'});
 assert.deepEqual(calls,['PUT','GET']);
});
