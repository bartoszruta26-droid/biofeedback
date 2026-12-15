const assert = require("node:assert/strict");
const test = require("node:test");
const { ApiError, createApiClient } = require("./api-client.js");

test("cancelling the caller during response reading does not become a deadline or cancel the next read", async () => {
  let started, observedAbort = false, requests = 0;
  const reading = new Promise(resolve => { started = resolve; });
  const caller = new AbortController();
  const api = createApiClient({
    requestTimeoutMs: 1500,
    fetchImpl: async (_url, init) => {
      if (++requests !== 1) return { ok: true, status: 200, text: async () => '{"ready":true}' };
      return {
        ok: true, status: 200,
        text: () => new Promise((_, reject) => {
          init.signal.addEventListener("abort", () => {
            observedAbort = true;
            reject(Object.assign(new Error("synthetic interruption"), { name: "AbortError" }));
          }, { once: true });
          started();
        })
      };
    }
  });
  const first = api.request("/api/v1/status", { signal: caller.signal });
  const rejection = assert.rejects(first, error =>
    error instanceof ApiError && error.message === "API is unavailable" &&
    error.code !== "REQUEST_TIMEOUT");
  await reading;
  caller.abort();
  await rejection;
  assert.equal(observedAbort, true);
  assert.deepEqual(await api.getStatus(), { ready: true });
  assert.equal(requests, 2);
});
