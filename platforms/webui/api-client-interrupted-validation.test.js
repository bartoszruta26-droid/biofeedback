"use strict";

const assert = require("node:assert/strict");
const test = require("node:test");
const { ApiError, createApiClient } = require("./api-client.js");

test("an interrupted validation receipt keeps HTTP 422 without retrying", async () => {
  const calls = [];
  const original = { id: "fixture", version: 3, label: "Fikcyjny zapis" };
  const draft = { label: "Fikcyjna wersja" };
  const client = createApiClient({
    fetchImpl: async (url, init) => {
      const method = init.method || "GET";
      calls.push([method, url, init.body ? JSON.parse(init.body) : null]);
      return method === "PUT" ?
        { status: 422, ok: false, text: async () => { throw Error("synthetic read interruption"); } } :
        { status: 200, ok: true, text: async () => JSON.stringify(original) };
    }
  });
  const result = await Promise.allSettled([
    client.updateResource("training-results", "fixture", 3, draft),
    client.getResource("training-results", "fixture")
  ]);
  assert.equal(result[0].status, "rejected");
  assert.ok(result[0].reason instanceof ApiError);
  assert.equal(result[0].reason.status, 422);
  assert.equal(result[0].reason.payload, null);
  assert.deepEqual(result[1], { status: "fulfilled", value: original });
  assert.deepEqual(calls, [
    ["PUT", "/api/v1/training-results/fixture", { expected_version: 3, record: draft }],
    ["GET", "/api/v1/training-results/fixture", null]
  ]);
});

test("canceling while reading validation details remains an abort rather than HTTP 422", async () => {
  const caller = new AbortController();
  const client = createApiClient({
    fetchImpl: async (_url, init) => ({
      status: 422, ok: false,
      text() {
        caller.abort();
        assert.equal(init.signal.aborted, true);
        throw Object.assign(Error("synthetic abort"), { name: "AbortError" });
      }
    })
  });
  await assert.rejects(client.request("/api/v1/training-results/fixture", {
    method: "PUT", signal: caller.signal
  }), error => error instanceof ApiError && error.status === 0 && error.code === undefined);
});
