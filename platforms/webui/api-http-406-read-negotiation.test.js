"use strict";

const assert = require("node:assert/strict");
const test = require("node:test");
const {createApiClient, ApiError} = require("./api-client.js");

for (const detail of [null, "Fixture rejects the requested format"]) {
  test("HTTP 406 stays a failure instead of an empty list: " + (detail ? "JSON" : "empty body"), async () => {
    const requests = [];
    const api = createApiClient({
      baseUrl: "https://fixture.invalid",
      async fetchImpl(url, init) {
        requests.push({url, accept:init.headers.Accept, method:init.method ?? "GET"});
        return requests.length === 1
          ? new Response(detail === null ? null : JSON.stringify({message:detail}), {status:406})
          : new Response(JSON.stringify({items:[]}), {status:200});
      },
    });
    await assert.rejects(api.listResources("training-sessions"), error => {
      assert.ok(error instanceof ApiError);
      assert.equal(error.status,406);
      assert.equal(error.message,detail ?? "API request failed");
      assert.deepEqual(error.payload, detail ? {message:detail} : null);
      return true;
    });
    assert.equal(requests.length,1);
    assert.deepEqual(await api.listResources("training-sessions"), {items:[]});
    const expected = {url:"https://fixture.invalid/api/v1/training-sessions",accept:"application/json",method:"GET"};
    assert.deepEqual(requests,[expected,expected]);
  });
}
