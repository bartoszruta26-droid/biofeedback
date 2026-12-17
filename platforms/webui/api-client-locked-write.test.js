"use strict";

const assert = require("node:assert/strict");
const test = require("node:test");
const { createApiClient } = require("./api-client.js");

test("a locked update stays unconfirmed until a separate read and explicit new write", async () => {
  const calls = [];
  const draft = Object.freeze({ label: "Fikcyjny wpis" });
  const locked = { message: "Fikcyjna blokada wpisu", reason: "LOCKED" };
  const client = createApiClient({
    baseUrl: "https://fixture.example",
    fetchImpl: async (url, init) => {
      const method = init.method || "GET";
      calls.push([new URL(url).pathname, method, init.body ? JSON.parse(init.body) : null]);
      const current = calls.length;
      assert.ok(current <= 3, "the API client must not replay requests");
      const [status, contents] = [
        [423, locked],
        [200, { id: "example", version: 4 }],
        [200, { id: "example", version: 5, ...draft }],
      ][current - 1];
      return { ok: status === 200, status, text: async () => JSON.stringify(contents) };
    },
  });
  const path = "/api/v1/game-sessions/example";
  await assert.rejects(client.updateResource("game-sessions", "example", 3, draft), error => {
    assert.equal(error.status, 423);
    assert.equal(error.message, locked.message);
    assert.deepEqual(error.payload, locked);
    return true;
  });
  assert.deepEqual(calls, [[path, "PUT", { expected_version: 3, record: draft }]]);

  const latest = await client.getResource("game-sessions", "example");
  assert.equal(latest.version, 4);
  assert.deepEqual(calls.at(-1), [path, "GET", null]);
  assert.equal(calls.length, 2);
  const receipt = await client.updateResource("game-sessions", "example", latest.version, draft);
  assert.equal(receipt.version, 5);
  assert.deepEqual(calls.at(-1), [path, "PUT", { expected_version: 4, record: draft }]);
  assert.equal(calls.length, 3);
});
