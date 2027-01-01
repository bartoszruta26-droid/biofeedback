"use strict";

const assert = require("node:assert/strict");
const test = require("node:test");
const { ApiError, createApiClient } = require("./api-client.js");

for (const method of ["PUT", "DELETE"]) {
  test(`${method}: omitted and explicit null versions remain distinct in parallel`, async () => {
    const calls = [];
    const api = createApiClient({ fetchImpl: (url, init) => new Promise(resolve => {
      calls.push({url, method: init.method || "GET", data: init.body && JSON.parse(init.body), resolve});
    }) });
    const issue = (name, version) => method === "PUT"
      ? api.updateResource("training-sessions", name, version, {label: name})
      : api.deleteResource("training-sessions", name, version);
    const omitted = issue("fixture-a");
    const explicit = issue("fixture-b", null);
    const omissions = assert.rejects(omitted, error => error instanceof ApiError &&
      error.status === 428 && error.payload?.message === "missing fixture version");
    const nulls = assert.rejects(explicit, error => error instanceof ApiError &&
      error.status === 422 && error.payload?.message === "null fixture version");
    assert.equal(calls.length, 2);
    assert.deepEqual(calls.map(c => [c.method, new URL(c.url, "http://localhost").pathname]),
      [[method, "/api/v1/training-sessions/fixture-a"], [method, "/api/v1/training-sessions/fixture-b"]]);
    function receipt(request) {
      const provided = Object.hasOwn(request.data, "expected_version");
      const status = provided ? 422 : 428;
      const message = provided ? "null fixture version" : "missing fixture version";
      request.resolve({status, ok: false, text: async () => JSON.stringify({message})});
    }
    receipt(calls[1]);
    receipt(calls[0]);
    await Promise.all([omissions, nulls]);
    assert.deepEqual(calls.map(c => c.data), method === "PUT" ? [
      {record: {label: "fixture-a"}}, {expected_version: null, record: {label: "fixture-b"}},
    ] : [{}, {expected_version: null}]);
    assert.equal(calls.length, 2, "neither rejected operation was replayed");
  });
}
