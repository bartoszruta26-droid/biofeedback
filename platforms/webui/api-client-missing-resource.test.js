"use strict";

const assert = require("node:assert/strict");
const test = require("node:test");
const { ApiError, createApiClient } = require("./api-client.js");

test("missing individual resource is not replaced by a collection result", async () => {
  const calls = [];
  const id = "fixture item";
  const missing = { message: "Nie znaleziono fikcyjnego wyniku", code: "not_found" };
  const rows = [{ id: "other fixture", score: 0 }];
  const api = createApiClient({
    fetchImpl: async (url, { method = "GET" }) => {
      calls.push([url, method]);
      const isIndividual = url.endsWith("/fixture%20item");
      return { ok: !isIndividual, status: isIndividual ? 404 : 200,
        text: async () => JSON.stringify(isIndividual ? missing : rows) };
    },
  });

  await assert.rejects(api.getResource("game-results", id), error => {
    assert.ok(error instanceof ApiError);
    assert.equal(error.status, 404);
    assert.equal(error.message, missing.message);
    assert.deepEqual(error.payload, missing);
    return true;
  });
  assert.deepEqual(calls, [["/api/v1/game-results/fixture%20item", "GET"]]);
  assert.deepEqual(await api.listResources("game-results"), rows);
  assert.deepEqual(calls, [
    ["/api/v1/game-results/fixture%20item", "GET"],
    ["/api/v1/game-results", "GET"],
  ]);
});
