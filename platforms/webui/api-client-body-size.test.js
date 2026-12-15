const assert = require("node:assert/strict");
const { test } = require("node:test");
const { ApiError, createApiClient } = require("./api-client.js");

test("a refused save preserves its size error and only an explicit smaller draft is sent", async () => {
  const calls = [];
  const first = { title: "Próba", notes: "synthetic long draft" };
  const smaller = { title: "Próba", notes: "" };
  const refusal = { message: "Synthetic size limit", maximum: 16 };
  const api = createApiClient({ fetchImpl: async (url, init) => {
    calls.push([url, init.method, JSON.parse(init.body)]);
    return calls.length === 1
      ? { ok: false, status: 413, text: async () => JSON.stringify(refusal) }
      : { ok: true, status: 201, text: async () => '{"id":"fixture-created"}' };
  } });
  await assert.rejects(api.createGameSession(first), error => {
    assert.ok(error instanceof ApiError);
    assert.equal(error.status, 413);
    assert.equal(error.message, refusal.message);
    assert.deepEqual(error.payload, refusal);
    return true;
  });
  assert.deepEqual(calls, [["/api/v1/game-sessions", "POST", first]]);
  assert.deepEqual(await api.createGameSession(smaller), { id: "fixture-created" });
  assert.deepEqual(calls, [
    ["/api/v1/game-sessions", "POST", first],
    ["/api/v1/game-sessions", "POST", smaller]
  ]);
});
