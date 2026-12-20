"use strict";

const assert = require("node:assert/strict");
const test = require("node:test");
const { ApiError, createApiClient } = require("./api-client.js");

for (const rows of [[], [{id:"fixture-kept", label:"Drugi fikcyjny wpis"}]]) {
  test("a successful empty delete receipt is not the separately read list: " + rows.length, async () => {
    const base = "/api/v1/game-results", target = base + "/fixture-removed";
    const calls = [];
    const client = createApiClient({
      async fetchImpl(url, init) {
        const method = init.method ?? "GET";
        calls.push([url, method]);
        if (url === target && method === "DELETE") {
          assert.deepEqual(JSON.parse(init.body), {expected_version:7});
          return new Response(null, {status:204});
        }
        if (url === target && method === "GET") {
          return new Response('{"message":"Brak fikcyjnego wpisu"}', {status:404});
        }
        assert.equal(url, base);
        assert.equal(method, "GET");
        return new Response(JSON.stringify(rows), {status:200});
      }
    });
    assert.equal(await client.deleteResource("game-results", "fixture-removed", 7), null);
    assert.deepEqual(calls, [[target,"DELETE"]]);
    assert.deepEqual(await client.listResources("game-results"), rows);
    await assert.rejects(client.getResource("game-results", "fixture-removed"), err => {
      assert.ok(err instanceof ApiError);
      assert.equal(err.status, 404);
      assert.equal(err.message, "Brak fikcyjnego wpisu");
      return true;
    });
    assert.deepEqual(calls, [[target,"DELETE"],[base,"GET"],[target,"GET"]]);
  });
}
