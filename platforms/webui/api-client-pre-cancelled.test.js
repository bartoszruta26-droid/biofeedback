const test = require("node:test");
const assert = require("node:assert/strict");
const { ApiError, createApiClient } = require("./api-client.js");

test("pre-cancelled input arrives as cancelled and cannot cancel a fresh read", async () => {
  const caller = new AbortController();
  caller.abort();
  const options = Object.freeze({ signal: caller.signal });
  const signals = [];
  const api = createApiClient({
    fetchImpl: async (_url, init) => {
      signals.push(init.signal);
      if (init.signal.aborted) {
        throw Object.assign(new Error("synthetic prior cancellation"), { name: "AbortError" });
      }
      return { ok: true, status: 200, text: async () => '{"ready":true}' };
    }
  });
  await assert.rejects(api.request("/api/v1/status", options), error =>
    error instanceof ApiError && error.status === 0 && error.code !== "REQUEST_TIMEOUT");
  assert.equal(signals[0].aborted, true);
  assert.notEqual(signals[0], caller.signal);
  assert.deepEqual(await api.getStatus(), { ready: true });
  assert.equal(signals.length, 2);
  assert.equal(signals[1].aborted, false);
  assert.notEqual(signals[0], signals[1]);
});
