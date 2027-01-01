/* Synthetic fetch only; no server or patient records. */
const assert=require("node:assert/strict");
const test=require("node:test");
const {createApiClient, ApiError}=require("./api-client.js");

test("cancelling one pending write leaves the other independent and does not replay",async()=>{
 const aborted=new AbortController(),calls=[];
 let finishOther,otherSignal;
 const client=createApiClient({baseUrl:"https://example.invalid",requestTimeoutMs:200,
  fetchImpl(url,init){
   const path=new URL(url).pathname,method=init.method??"GET";
   calls.push([path,method]);
   if(method==="GET")return Promise.resolve(new Response('{"version":5}'));
   return new Promise((resolve,reject)=>{
    const onAbort=()=>reject(new DOMException("synthetic transport abort","AbortError"));
    init.signal.addEventListener("abort",onAbort,{once:true});
    if(path.endsWith("/other")){
     otherSignal=init.signal;
     finishOther=()=>{init.signal.removeEventListener("abort",onAbort);resolve(new Response('{"version":6}'));};
    }
   });
  }
 });
 const base="/api/v1/training-results/";
 const first=client.request(base+"one",{method:"PUT",body:'{"fixture":1}',signal:aborted.signal});
 const second=client.request(base+"other",{method:"PUT",body:'{"fixture":2}'});
 const rejection=assert.rejects(first,error=>error instanceof ApiError&&error.status===0&&error.code!=="REQUEST_TIMEOUT");
 assert.equal(typeof finishOther,"function");
 aborted.abort();
 assert.equal(otherSignal.aborted,false);
 finishOther();
 await rejection;
 assert.deepEqual(await second,{version:6});
 assert.deepEqual(await client.getResource("training-results","one"),{version:5});
 assert.deepEqual(calls,[[base+"one","PUT"],[base+"other","PUT"],[base+"one","GET"]]);
});
