"use strict";

const test = require("node:test");
const assert = require("node:assert/strict");
const { createApiClient, ApiError } = require("./api-client.js");

test("an individual record operation without an identifier never sends a request", () => {
  let calls = 0;
  const api = createApiClient({ fetchImpl: async () => { calls++; return { ok: true, status: 204, text: async () => "" }; } });
  for (const method of ["getResource", "updateResource", "deleteResource"]) {
    for (const id of [undefined, null, "", " \t"]) {
      assert.throws(() => api[method]("training-sessions", id, 1, {}),
        error => error instanceof ApiError && error.status === 400 && error.message === "Resource identifier is required");
    }
  }
  assert.equal(calls, 0);
});

test("an explicit zero identifier and collection operations keep their routes", async () => {
  const calls = [];
  const api = createApiClient({ fetchImpl: async (url, init) => {
    calls.push([url, init.method || "GET"]);
    return { ok: true, status: 204, text: async () => "" };
  } });
  await api.listResources("training-sessions");
  await api.createResource("training-sessions", {});
  await api.getResource("training-sessions", 0);
  await api.updateResource("training-sessions", 0, 1, {});
  await api.deleteResource("training-sessions", 0, 2);
  assert.deepEqual(calls, [
    ["/api/v1/training-sessions", "GET"], ["/api/v1/training-sessions", "POST"],
    ["/api/v1/training-sessions/0", "GET"], ["/api/v1/training-sessions/0", "PUT"],
    ["/api/v1/training-sessions/0", "DELETE"],
  ]);
});
