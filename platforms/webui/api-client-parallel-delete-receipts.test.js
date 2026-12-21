"use strict";
const assert = require("node:assert/strict");
const test = require("node:test");
const { ApiError, createApiClient } = require("./api-client.js");

for (const successFirst of [true, false]) {
  test("parallel deletes keep the empty receipt and conflict separate; " +
       (successFirst ? "success first" : "conflict first"), { timeout: 2000 }, async () => {
    const calls = [];
    const release = new Map();
    const prefix = "/api/v1/training-sessions/";
    const deletedPath = prefix + "fixture%20A", stalePath = prefix + "fixture%20B";
    const detail = { message: "Fikcyjny konflikt wersji", current_version: 12 };
    const api = createApiClient({
      requestTimeoutMs: 1000,
      async fetchImpl(path, init) {
        calls.push([path, init.method || "GET", init.body ? JSON.parse(init.body) : null]);
        assert.equal(init.method, "DELETE");
        assert.ok(path === deletedPath || path === stalePath);
        const status = path === deletedPath ? 204 : 409;
        const body = new Promise(resolve => release.set(path, resolve));
        return { status, ok: status === 204, text: () => body };
      }
    });
    const recorded = promise => promise.then(value => ({ value }), error => ({ error }));
    const first = recorded(api.deleteResource("training-sessions", "fixture A", 3));
    const second = recorded(api.deleteResource("training-sessions", "fixture B", 11));
    assert.deepEqual([...release.keys()], [deletedPath, stalePath]);

    const finishSuccess = () => release.get(deletedPath)("");
    const finishConflict = () => release.get(stalePath)(JSON.stringify(detail));
    try {
      if (successFirst) {
        finishSuccess();
        assert.deepEqual(await first, { value: null });
        finishConflict();
      } else {
        finishConflict();
        assert.equal((await second).error?.status, 409);
        finishSuccess();
      }
      assert.deepEqual(await first, { value: null });
      const { error } = await second;
      assert.ok(error instanceof ApiError);
      assert.equal(error.status, 409);
      assert.equal(error.message, detail.message);
      assert.deepEqual(error.payload, detail);
      assert.deepEqual(calls, [
        [deletedPath, "DELETE", { expected_version: 3 }],
        [stalePath, "DELETE", { expected_version: 11 }]
      ]);
    } finally {
      finishSuccess();
      finishConflict();
      await Promise.all([first, second]);
    }
  });
}
