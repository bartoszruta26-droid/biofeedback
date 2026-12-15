"use strict";

const assert = require("node:assert/strict");
const test = require("node:test");
const { ApiError, createApiClient } = require("./api-client.js");

test("an update to a missing target is not retried as creation", async () => {
  const calls = [];
  const collection = "/api/v1/training-results";
  const errorBody = { message: "Synthetic result no longer exists", code: "NOT_FOUND" };
  const existing = { items: [{ id: "other-fixture", version: 3 }] };
  const api = createApiClient({
    fetchImpl: async (url, init) => {
      const method = init.method ?? "GET";
      const body = init.body ? JSON.parse(init.body) : null;
      calls.push([url, method, body]);
      if (url === collection + "/removed-fixture" && method === "PUT") {
        return { status: 404, ok: false, text: async () => JSON.stringify(errorBody) };
      }
      if (url === collection && method === "GET") {
        return { status: 200, ok: true, text: async () => JSON.stringify(existing) };
      }
      assert.fail("Unexpected method or address: " + method + " " + url);
    }
  });

  const draft = { label: "Fikcyjna edycja" };
  await assert.rejects(api.updateResource("training-results", "removed-fixture", 4, draft), error => {
    assert.ok(error instanceof ApiError);
    assert.equal(error.status, 404);
    assert.deepEqual(error.payload, errorBody);
    return true;
  });
  assert.deepEqual(calls, [
    [collection + "/removed-fixture", "PUT", { expected_version: 4, record: draft }]
  ]);
  assert.deepEqual(await api.listResources("training-results"), existing);
  assert.deepEqual(calls.slice(1), [[collection, "GET", null]]);
});
