"use strict";
const assert = require("node:assert/strict");
const test = require("node:test");
const { ApiError, createApiClient } = require("./api-client");
test("a late stale deletion on the same URL does not invalidate a completed update", { timeout: 1000 }, async () => {
 const route = "/api/v1/training-sessions/rw-demo";
 const updated = { id: "rw-demo", version: 5, label: "Synthetic draft" };
 const conflict = { message: "Synthetic precondition failure", current_version: 5 };
 const reply = (status, payload) => ({ ok: status >= 200 && status < 300, status, text: async () => JSON.stringify(payload) });
 const calls = []; let finishDelete;
 const api = createApiClient({ fetchImpl: async (url, init) => {
  assert.equal(url, route); const method = init.method || "GET";
  calls.push([method, init.body === undefined ? undefined : JSON.parse(init.body)]);
  if (method === "DELETE") { assert.equal(finishDelete, undefined); return new Promise(resolve => { finishDelete = resolve; }); }
  return reply(200, updated);
 }});
 const deletion = assert.rejects(api.deleteResource("training-sessions", "rw-demo", 3), error => {
  assert.ok(error instanceof ApiError); assert.equal(error.status, 412); assert.deepEqual(error.payload, conflict); return true;
 });
 const saved = await api.updateResource("training-sessions", "rw-demo", 4, { label: "Synthetic draft" });
 assert.deepEqual(saved, updated); assert.equal(typeof finishDelete, "function");
 finishDelete(reply(412, conflict)); await deletion;
 assert.deepEqual(await api.getResource("training-sessions", "rw-demo"), saved);
 assert.deepEqual(calls, [["DELETE", {expected_version:3}], ["PUT",{expected_version:4,record:{label:"Synthetic draft"}}], ["GET",undefined]]);
});
