"use strict";

const assert = require("node:assert/strict");
const test = require("node:test");
const { ApiError, createApiClient } = require("./api-client.js");

const response = (status, data) => ({
  ok: status >= 200 && status < 300,
  status,
  text: async () => JSON.stringify(data)
});

test("an explicit retry uses the version from a fresh read, not the conflict hint", async () => {
  const calls = [];
  const path = "/api/v1/training-sessions/fixture";
  const firstDraft = { label: "Draft before review" };
  const reviewedDraft = { label: "Draft after review" };
  const conflict = { message: "Synthetic conflict", current_version: 3 };
  const fresh = { id: "fixture", label: "Synthetic newer value", version: 4 };
  const saved = { id: "fixture", ...reviewedDraft, version: 5 };
  const api = createApiClient({
    fetchImpl: async (url, init) => {
      const method = init.method ?? "GET";
      const body = init.body ? JSON.parse(init.body) : null;
      calls.push([url, method, body]);
      if (calls.length === 1) return response(409, conflict);
      if (calls.length === 2) return response(200, fresh);
      if (calls.length === 3) return response(200, saved);
      throw new Error("Unexpected request");
    }
  });

  await assert.rejects(api.updateResource("training-sessions", "fixture", 2, firstDraft), error => {
    assert.ok(error instanceof ApiError);
    assert.equal(error.status, 409);
    assert.deepEqual(error.payload, conflict);
    return true;
  });
  assert.equal(calls.length, 1);
  const observed = await api.getResource("training-sessions", "fixture");
  assert.deepEqual(observed, fresh);
  assert.equal(calls.length, 2);
  assert.deepEqual(await api.updateResource("training-sessions", "fixture", observed.version, reviewedDraft), saved);
  assert.deepEqual(calls, [
    [path, "PUT", { expected_version: 2, record: firstDraft }],
    [path, "GET", null],
    [path, "PUT", { expected_version: 4, record: reviewedDraft }]
  ]);
});
