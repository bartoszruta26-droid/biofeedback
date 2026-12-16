const test = require("node:test");
const assert = require("node:assert/strict");
const { ApiError, createApiClient } = require("./api-client.js");

for (const removed of [false, true]) {
  test("an unconfirmed delete is not replayed; a fresh read can see " + (removed ? "absence" : "the old record"), async () => {
    const calls = [];
    const endpoint = "/api/v1/training-sessions/fixture-draft";
    const prior = { label: "Synthetic draft", version: 7 };
    let current = prior;
    const api = createApiClient({
      fetchImpl: async (url, init) => {
        const method = init.method ?? "GET";
        calls.push([method, url, init.body]);
        if (method === "DELETE") {
          if (removed) current = null;
          throw new Error("synthetic transport loss");
        }
        if (current === null) return { ok:false, status:404, text:async () => '{"message":"Not found"}' };
        return { ok:true, status:200, text:async () => JSON.stringify(current) };
      },
    });

    await assert.rejects(api.deleteResource("training-sessions", "fixture-draft", 7),
      error => error instanceof ApiError && error.status === 0);
    assert.deepEqual(calls, [["DELETE", endpoint, '{"expected_version":7}']]);
    const read = api.getResource("training-sessions", "fixture-draft");
    if (removed) await assert.rejects(read, error => error instanceof ApiError && error.status === 404);
    else assert.deepEqual(await read, prior);
    assert.deepEqual(calls, [["DELETE", endpoint, '{"expected_version":7}'], ["GET", endpoint, undefined]]);
  });
}
