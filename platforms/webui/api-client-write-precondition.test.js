/* SPDX-License-Identifier: MIT */
"use strict";

const assert = require("node:assert/strict");
const test = require("node:test");
const {ApiError, createApiClient} = require("./api-client.js");

for (const method of ["PUT", "DELETE"]) {
  test(method + " keeps a failed precondition distinct from a saved draft", async () => {
    const calls = [];
    const detail = {message: "Synthetic precondition failed", current_version: 4};
    const fresh = {id: "fixture-plan", version: 4, title: "Current synthetic value"};
    const draft = Object.freeze({title: "Local synthetic draft"});
    const api = createApiClient({
      fetchImpl: async (url, init) => {
        const verb = init.method || "GET";
        calls.push({url, verb, body: init.body ? JSON.parse(init.body) : undefined});
        return verb === "GET"
          ? {ok: true, status: 200, text: async () => JSON.stringify(fresh)}
          : {ok: false, status: 412, text: async () => JSON.stringify(detail)};
      }
    });
    const kind = "training-sessions", id = "fixture-plan";
    const update = method === "PUT" ? api.updateResource(kind, id, 3, draft)
      : api.deleteResource(kind, id, 3);
    await assert.rejects(update, error => {
      assert.ok(error instanceof ApiError);
      assert.equal(error.status, 412);
      assert.equal(error.message, detail.message);
      assert.deepEqual(error.payload, detail);
      return true;
    });
    const url = "/api/v1/training-sessions/fixture-plan";
    const body = method === "PUT" ? {expected_version: 3, record: draft} : {expected_version: 3};
    assert.deepEqual(calls, [{url, verb:method, body}]);
    assert.deepEqual(await api.getResource(kind, id), fresh);
    assert.deepEqual(calls, [{url, verb:method, body}, {url, verb:"GET", body:undefined}]);
  });
}
