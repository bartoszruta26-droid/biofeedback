"use strict";

const assert = require("node:assert/strict");
const test = require("node:test");
const { createApiClient } = require("./api-client.js");

for (const phase of ["headers", "body"]) {
  test("caller cancellation rejects an otherwise successful synthetic receipt: " + phase, {timeout: 2000}, async () => {
    const caller = new AbortController();
    const calls = [];
    let release, enterBody;
    const pending = new Promise(resolve => { release = resolve; });
    const bodyStarted = new Promise(resolve => { enterBody = resolve; });
    const receipt = '{"id":"fixture","version":2}';
    const api = createApiClient({
      requestTimeoutMs: 10000,
      async fetchImpl(path, init) {
        calls.push([path, init.method ?? "GET"]);
        if (init.method !== "PUT") return new Response('{"ready":true}');
        if (phase === "headers") {
          await pending;
          return new Response(receipt, {status: 200});
        }
        return {ok: true, status: 200, text() {
          enterBody();
          return pending.then(() => receipt);
        }};
      },
    });
    const edit = api.request("/api/v1/training-results/fixture",
      {method: "PUT", signal: caller.signal});
    const rejected = assert.rejects(edit, error => {
      assert.equal(error.name, "ApiError");
      assert.equal(error.status, 0);
      assert.notEqual(error.code, "REQUEST_TIMEOUT");
      return true;
    });
    if (phase === "body") await bodyStarted;
    caller.abort();
    release();
    await rejected;
    assert.deepEqual(await api.getStatus(), {ready: true});
    assert.deepEqual(calls, [
      ["/api/v1/training-results/fixture", "PUT"], ["/api/v1/status", "GET"],
    ]);
  });
}
