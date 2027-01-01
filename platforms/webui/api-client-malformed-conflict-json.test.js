"use strict";

const assert = require("node:assert/strict");
const test = require("node:test");
const { ApiError, createApiClient } = require("./api-client.js");

for (const status of [409, 412]) {
  for (const body of ['{"message":"fixture text"', "   "]) {
    test("malformed conflict JSON preserves HTTP " + status + " and does not replay", async () => {
      const calls = [];
      const record = { label: "Fikcyjny zapis", value: 0 };
      const api = createApiClient({
        fetchImpl: async (url, init) => {
          calls.push([url, init.method || "GET", init.body]);
          if (init.method === "PUT") return {ok: false, status, text: async () => body};
          return {ok: true, status: 200, text: async () => '{"version":8,"label":"Nowszy fikcyjny rekord"}'};
        },
      });
      await assert.rejects(api.updateResource("game-results", "fixture-item", 7, record), error => {
        assert.ok(error instanceof ApiError);
        assert.equal(error.status, status);
        assert.equal(error.message, "API returned invalid JSON");
        assert.equal(error.payload, null);
        return true;
      });
      assert.equal(calls.length, 1, "the failed PUT must not be replayed");
      assert.deepEqual(JSON.parse(calls[0][2]), {expected_version: 7, record});
      assert.deepEqual(await api.getResource("game-results", "fixture-item"),
        {version: 8, label: "Nowszy fikcyjny rekord"});
      assert.deepEqual(calls.map(([url, method]) => [url, method]), [
        ["/api/v1/game-results/fixture-item", "PUT"],
        ["/api/v1/game-results/fixture-item", "GET"],
      ]);
    });
  }
}
