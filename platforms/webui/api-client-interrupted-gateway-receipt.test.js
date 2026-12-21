"use strict";

const assert = require("node:assert/strict");
const test = require("node:test");
const { ApiError, createApiClient } = require("./api-client.js");

for (const status of [502, 504]) {
  test("interrupted HTTP " + status + " update keeps its status while another read succeeds", async () => {
    const calls = [];
    let finishWrite;
    const failure = new Response(new ReadableStream({
      start(stream) {
        finishWrite = () => stream.error(new TypeError("synthetic response interrupted"));
      }
    }), { status });
    const api = createApiClient({
      async fetchImpl(url, options) {
        calls.push([url, options.method ?? "GET", options.body ? JSON.parse(options.body) : null]);
        if (options.method === "PUT") return failure;
        return new Response('{"label":"Fikcyjny odczyt","version":8}', { status: 200 });
      }
    });
    const write = api.updateResource("training-results", "fixture-a", 3, { label: "Fikcyjny szkic" });
    const rejected = assert.rejects(write, error => {
      assert.ok(error instanceof ApiError);
      assert.equal(error.status, status);
      assert.equal(error.message, "API request failed");
      assert.equal(error.payload, null);
      assert.equal(error.code, undefined, "a gateway status is not a local deadline");
      return true;
    });

    assert.deepEqual(await api.getResource("training-results", "fixture-b"),
      { label: "Fikcyjny odczyt", version: 8 });
    finishWrite();
    await rejected;
    assert.deepEqual(calls, [
      ["/api/v1/training-results/fixture-a", "PUT",
        { expected_version: 3, record: { label: "Fikcyjny szkic" } }],
      ["/api/v1/training-results/fixture-b", "GET", null]
    ]);
  });
}
