const test = require("node:test");
const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const vm = require("node:vm");
const source = fs.readFileSync(path.join(__dirname, "api-client.js"), "utf8");

test("the deadline for a DELETE awaiting its receipt is independent of a successful GET", async () => {
  const timers = new Map(), calls = [];
  let next = 0, entered, deleteSignal;
  const bodyStarted = new Promise(resolve => { entered = resolve; });
  const context = {
    module: { exports: {} }, AbortController,
    setTimeout(fn) { timers.set(++next, fn); return next; },
    clearTimeout(id) { timers.delete(id); }
  };
  vm.runInNewContext(source, context);
  const { createApiClient, ApiError } = context.module.exports;
  const endpoint = "/api/v1/training-results/fixture";
  const api = createApiClient({
    async fetchImpl(url, init) {
      calls.push([url, init.method ?? "GET"]);
      if (init.method === "DELETE") {
        assert.deepEqual(JSON.parse(init.body), { expected_version: 2 });
        deleteSignal = init.signal;
        return {
          ok: true, status: 200,
          text: () => new Promise((_, reject) => {
            init.signal.addEventListener("abort", () => {
              const abort = Error("synthetic abort");
              abort.name = "AbortError";
              reject(abort);
            }, { once: true });
            entered();
          })
        };
      }
      assert.notEqual(init.signal, deleteSignal);
      assert.equal(init.signal.aborted, false);
      return { ok: true, status: 200, text: async () => '{"id":"fixture","version":2}' };
    }
  });

  const pending = api.deleteResource("training-results", "fixture", 2);
  const failed = assert.rejects(pending, error =>
    error instanceof ApiError && error.code === "REQUEST_TIMEOUT" && error.status === 0);
  await bodyStarted;
  assert.equal((await api.getResource("training-results", "fixture")).version, 2);
  assert.deepEqual([...timers.keys()], [1]);
  assert.equal(deleteSignal.aborted, false);
  timers.get(1)();
  await failed;
  assert.equal(deleteSignal.aborted, true);
  assert.equal(timers.size, 0);
  assert.equal((await api.getResource("training-results", "fixture")).id, "fixture");
  assert.deepEqual(calls, [[endpoint, "DELETE"], [endpoint, "GET"], [endpoint, "GET"]]);
});
