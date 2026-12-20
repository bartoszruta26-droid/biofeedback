"use strict";

const assert = require("node:assert/strict");
const test = require("node:test");
const {createApiClient} = require("./api-client.js");

for (const [label, method, update] of [
  ["creation", "POST", client => client.createResource("training-results", {title:"Synthetic"})],
  ["update", "PUT", client => client.updateResource("training-results", "fixture", 3, {title:"Synthetic"})],
]) {
  test(`an empty HTTP 205 ${label} yields no record and is not replayed`, async () => {
    const calls = [];
    const client = createApiClient({baseUrl:"https://fixture.invalid", async fetchImpl(endpoint, init) {
      calls.push({path:new URL(endpoint).pathname, method:init.method || "GET"});
      if (init.method === method) return new Response(null, {status:205});
      assert.equal(init.method, undefined);
      return new Response(JSON.stringify([{id:"independent-fixture"}]), {status:200});
    }});
    const result = await update(client);
    assert.equal(result, null);
    assert.deepEqual(await client.listResources("training-results"), [{id:"independent-fixture"}]);
    assert.deepEqual(calls, [
      {path:"/api/v1/training-results" + (method === "PUT" ? "/fixture" : ""), method},
      {path:"/api/v1/training-results", method:"GET"}
    ]);
  });
}
