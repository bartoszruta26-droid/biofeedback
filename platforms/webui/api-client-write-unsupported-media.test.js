/* SPDX-License-Identifier: MIT */
const assert=require('node:assert/strict');
const {test}=require('node:test');
const {createApiClient}=require('./api-client.js');

test('415 preserves the write rejection without guessing a second encoding',async()=>{
 const calls=[];
 const result={label:'Fikcyjna notatka'};
 const api=createApiClient({fetchImpl:async (_path,init)=>{
  calls.push({method:init.method??'GET',contentType:init.headers['Content-Type'],body:init.body});
  if(init.method==='POST')return {ok:false,status:415,text:async()=>JSON.stringify({message:'Nieobsługiwany typ próbny'})};
  return {ok:true,status:200,text:async()=>JSON.stringify([])};
 }});
 await assert.rejects(api.createResource('game-results',result),
  error=>error.status===415 && error.message==='Nieobsługiwany typ próbny');
 assert.deepEqual(calls,[{method:'POST',contentType:'application/json',body:JSON.stringify(result)}]);
 assert.deepEqual(await api.listResources('game-results'),[]);
 assert.deepEqual(calls[1],{method:'GET',contentType:undefined,body:undefined});
 assert.equal(calls.length,2);
});
