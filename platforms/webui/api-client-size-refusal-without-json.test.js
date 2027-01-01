"use strict";

const assert=require("node:assert/strict");
const test=require("node:test");
const {ApiError,createApiClient}=require("./api-client.js");

for(const [kind,text] of [["HTML","<html>synthetic-proxy-label</html>"],["empty",""]]){
  test("a 413 " + kind + " receipt identifies size without replaying the draft",async()=>{
    const calls=[];
    const draft=Object.freeze({title:"Fikcyjna próba",notes:"synthetic draft"});
    const api=createApiClient({fetchImpl:async(url,init)=>{
      calls.push([url,init.method??"GET",init.body]);
      if(init.method==="POST")return {status:413,ok:false,text:async()=>text};
      return {status:200,ok:true,text:async()=>'{"items":[]}'};
    }});
    await assert.rejects(api.createGameSession(draft),error=>{
      assert.ok(error instanceof ApiError);
      assert.equal(error.status,413);
      assert.equal(error.message,"Request body is too large");
      assert.equal(error.payload,null);
      assert.doesNotMatch(error.message,/synthetic-proxy-label/);
      return true;
    });
    assert.deepEqual(calls, [["/api/v1/game-sessions","POST",JSON.stringify(draft)]]);
    assert.deepEqual(await api.getGameSessions(),{items:[]});
    assert.equal(calls.length,2);
    assert.deepEqual(calls[1],["/api/v1/game-sessions","GET",undefined]);
    assert.equal(draft.notes,"synthetic draft");
  });
}
