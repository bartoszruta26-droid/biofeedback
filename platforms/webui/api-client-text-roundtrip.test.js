const assert = require("node:assert/strict");
const { test } = require("node:test");
const { createApiClient } = require("./api-client.js");

test("versioned JSON preserves exact fixture text independently of search normalization",async()=>{
 const record=Object.freeze({ fixtureLabel:'  Zażółć / zaz\u0307ółć 🟢  ',
  fixtureNotes:'Linia 1\r\nLinia 2: "próba" i \\n jako dosłowny tekst' });
 const seen=[];
 let stored;
 const api=createApiClient({fetchImpl:async (url, options)=>{
  seen.push([url, options.method ?? "GET"]);
  if(options.method==="PUT"){
   assert.equal(options.headers["Content-Type"],"application/json");
   const wire=JSON.parse(Buffer.from(options.body,"utf8").toString("utf8"));
   assert.equal(wire.expected_version,2);
   assert.deepEqual(wire.record,record);
   stored=wire.record;
  }
  return {ok:true,status:200,text:async()=>JSON.stringify(stored)};
 }});
 const url="/api/v1/game-results/fixture";
 assert.deepEqual(await api.updateResource("game-results","fixture",2,record),record);
 assert.deepEqual(await api.getResource("game-results","fixture"),record);
 assert.deepEqual(seen,[[url,"PUT"],[url,"GET"]]);
});
