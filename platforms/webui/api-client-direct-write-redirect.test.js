"use strict";

const assert = require("node:assert/strict");
const test = require("node:test");
const { ApiError, createApiClient } = require("./api-client.js");

for (const status of [303, 307]) {
  test("a manual " + status + " receipt is not a confirmed write or automatic retry", async () => {
    const path = "/api/v1/game-results/fixture-a";
    const followup = "/api/v1/game-results/fixture-b";
    const calls = [];
    const client = createApiClient({ fetchImpl: async (target, init) => {
      calls.push([target, init.method || "GET", init.redirect]);
      if (init.method === "PUT") {
        assert.equal(target, path);
        return new Response('{"id":"fixture-a","version":8}', {
          status, headers: { Location: followup },
        });
      }
      assert.equal(target, followup);
      return new Response('{"id":"fixture-b","version":3}', {status:200});
    }});

    await assert.rejects(client.request(path, {
      method: "PUT", redirect: "manual", body: '{"expected_version":7}',
    }), error => error instanceof ApiError && error.status === status &&
      error.code !== "REQUEST_TIMEOUT");
    assert.deepEqual(calls, [[path, "PUT", "manual"]]);

    assert.deepEqual(await client.getResource("game-results", "fixture-b"),
      {id:"fixture-b",version:3});
    assert.deepEqual(calls, [[path, "PUT", "manual"], [followup, "GET", undefined]]);
  });
}
