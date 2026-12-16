"use strict";

const assert = require("node:assert/strict");
const test = require("node:test");
const { ApiError, createApiClient } = require("./api-client.js");

test("two write failures with HTTP 503 preserve only their own response details", async () => {
  const pending = [];
  const api = createApiClient({
    fetchImpl(url, options) {
      return new Promise(resolve => pending.push({
        url, method: options.method, body: JSON.parse(options.body), resolve
      }));
    }
  });
  const collection = "game-results";
  const writes = [
    api.updateResource(collection, "fixture-a", 6, { label: "Pierwsza próba" }),
    api.updateResource(collection, "fixture-b", 12, { label: "Druga próba" })
  ];
  const outcomes = Promise.allSettled(writes);
  assert.equal(pending.length, 2);
  const structured = { message: "Zapis chwilowo niedostępny", category: "fixture-b" };
  pending[1].resolve(new Response(JSON.stringify(structured), { status: 503 }));
  pending[0].resolve(new Response("<html>Fikcyjna strona zastępcza</html>", { status: 503 }));
  const [fallback, detailed] = await outcomes;
  for (const result of [fallback, detailed]) {
    assert.equal(result.status, "rejected");
    assert.ok(result.reason instanceof ApiError);
    assert.equal(result.reason.status, 503);
  }
  assert.equal(fallback.reason.message, "API request failed");
  assert.equal(fallback.reason.payload, null);
  assert.equal(detailed.reason.message, structured.message);
  assert.deepEqual(detailed.reason.payload, structured);
  assert.deepEqual(pending.map(({ url, method, body }) => [url, method, body]), [
    ["/api/v1/game-results/fixture-a", "PUT", {
      expected_version: 6, record: { label: "Pierwsza próba" }
    }],
    ["/api/v1/game-results/fixture-b", "PUT", {
      expected_version: 12, record: { label: "Druga próba" }
    }]
  ]);
});
