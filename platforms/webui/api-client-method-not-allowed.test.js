"use strict";

const assert = require("node:assert/strict");
const { test } = require("node:test");
const { ApiError, createApiClient } = require("./api-client.js");

test("an HTTP 405 mutation error stays separate from a successful read of the same item", async () => {
  const path = "/api/v1/game-results/fixture";
  const detail = { message: "Fixture: update unavailable", code: "METHOD_NOT_ALLOWED" };
  const entry = { id: "fixture", version: 7, label: "Unchanged" };
  const calls = [];
  const api = createApiClient({ fetchImpl: async (url, init) => {
    const method = init.method ?? "GET";
    calls.push([method, url, init.body ? JSON.parse(init.body) : null]);
    if (method === "PUT") {
      return new Response(JSON.stringify(detail), { status: 405, headers: { Allow: "GET" } });
    }
    assert.equal(method, "GET");
    return new Response(JSON.stringify(entry));
  } });

  const draft = { label: "Fictional edit" };
  await assert.rejects(api.updateResource("game-results", "fixture", 7, draft), error => {
    assert.ok(error instanceof ApiError);
    assert.equal(error.status, 405);
    assert.equal(error.message, detail.message);
    assert.deepEqual(error.payload, detail);
    return true;
  });
  const mutation = ["PUT", path, { expected_version: 7, record: draft }];
  assert.deepEqual(calls, [mutation], "do not retry or switch methods after a rejected write");
  assert.deepEqual(await api.getResource("game-results", "fixture"), entry);
  assert.deepEqual(calls, [mutation, ["GET", path, null]]);
});
