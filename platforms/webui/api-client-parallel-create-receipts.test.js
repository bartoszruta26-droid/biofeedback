"use strict";

const assert = require("node:assert/strict");
const test = require("node:test");
const {createApiClient} = require("./api-client.js");

test("two creates in the same collection receive their own confirmations in reverse order", async () => {
  const calls = [], completed = [];
  const drafts = [{label:"Fikcyjna próba A"}, {label:"Fikcyjna próba B"}];
  const receipts = [{id:"fixture-a", ...drafts[0]}, {id:"fixture-b", ...drafts[1]}];
  const route = "/api/v1/game-results";
  const api = createApiClient({
    fetchImpl(url, init) {
      return new Promise(resolve => {
        calls.push({
          url, method:init.method, body:JSON.parse(init.body),
          respond: data => resolve({ok:true,status:201,text:async () => JSON.stringify(data)})
        });
      });
    }
  });

  const writes = drafts.map((draft, index) =>
    api.createResource("game-results", draft).then(value => {
      completed.push(index);
      return value;
    })
  );
  try {
    assert.deepEqual(calls.map(({url,method,body})=>[url,method,body]),
      drafts.map(draft=>[route,"POST",draft]));
    calls[1].respond(receipts[1]);
    assert.deepEqual(await writes[1],receipts[1]);
    assert.deepEqual(completed,[1]);

    calls[0].respond(receipts[0]);
    assert.deepEqual(await writes[0],receipts[0]);
    assert.deepEqual(completed,[1,0]);
    assert.equal(calls.length,2);
  } finally {
    calls.forEach((call,index)=>call.respond(receipts[index]));
    await Promise.allSettled(writes);
  }
});
