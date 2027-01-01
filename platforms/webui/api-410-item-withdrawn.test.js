"use strict";

const assert = require("node:assert/strict");
const { test } = require("node:test");
const { createApiClient, ApiError } = require("./api-client.js");

test("a withdrawn item does not turn an individual read into a collection fallback", async () => {
  const calls = [];
  const detail = { message: "Synthetic item was withdrawn" };
  const api = createApiClient({ fetchImpl: async (url, init) => {
    calls.push([url, init.method ?? "GET"]);
    if (calls.length === 1) return { ok: false, status: 410, text: async () => JSON.stringify(detail) };
    return { ok: true, status: 200, text: async () => "[]" };
  }});

  await assert.rejects(
    api.getResource("training-sessions", "fixture-old"),
    error => {
      assert.ok(error instanceof ApiError);
      assert.equal(error.status, 410);
      assert.equal(error.message, detail.message);
      assert.deepEqual(error.payload, detail);
      return true;
    },
  );
  assert.deepEqual(calls, [["/api/v1/training-sessions/fixture-old", "GET"]]);

  // The later collection read really is empty and is sent only on request.
  assert.deepEqual(await api.getTrainingSessions(), []);
  assert.deepEqual(calls, [
    ["/api/v1/training-sessions/fixture-old", "GET"],
    ["/api/v1/training-sessions", "GET"],
  ]);
});
