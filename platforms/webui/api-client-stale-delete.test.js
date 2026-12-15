"use strict";
const assert = require("node:assert/strict");
const test = require("node:test");
const { ApiError, createApiClient } = require("./api-client.js");

test("a stale delete is not replayed with a new revision until explicitly requested", async () => {
  const state = { id: "fixture-delete", version: 3, title: "Synthetic entry" };
  const calls = [];
  let removed = false;
  const fixtureResponse = (status, data) => ({
    ok: status >= 200 && status < 300, status,
    text: async () => data == null ? "" : JSON.stringify(data)
  });
  const api = createApiClient({
    fetchImpl: async (url, init) => {
      const method = init.method ?? "GET";
      const revision = init.body ? JSON.parse(init.body).expected_version : null;
      calls.push({ url, method, revision });
      if (method === "GET") return fixtureResponse(removed ? 404 : 200, removed ? null : state);
      if (method !== "DELETE") throw new Error("unexpected fixture method");
      if (revision !== state.version) return fixtureResponse(409, { message: "Revision conflict" });
      removed = true;
      return fixtureResponse(204, null);
    }
  });
  const endpoint = "/api/v1/training-sessions/fixture-delete";
  const deleteAt = version => api.deleteResource("training-sessions", state.id, version);
  const read = () => api.getResource("training-sessions", state.id);
  await assert.rejects(deleteAt(2), error => error instanceof ApiError && error.status === 409);
  assert.deepEqual(calls, [{ url: endpoint, method: "DELETE", revision: 2 }]);
  assert.equal(removed, false);
  const current = await read();
  assert.deepEqual(current, state);
  assert.equal(await deleteAt(current.version), null);
  assert.deepEqual(calls.map(({ method, revision }) => [method, revision]),
    [["DELETE", 2], ["GET", null], ["DELETE", 3]]);
  await assert.rejects(read(), error => error instanceof ApiError && error.status === 404);
});
