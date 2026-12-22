const assert = require("node:assert/strict");
const fs = require("node:fs");
const vm = require("node:vm");
const test = require("node:test");

const source = fs.readFileSync(require.resolve("./api-client.js"), "utf8");

for (const receipt of ["valid", "timeout"]) {
  test("invalid read JSON does not retire another write's deadline: " + receipt, async () => {
    const scheduled = new Map(), calls = [];
    const env = {
      module: { exports: {} }, AbortController,
      setTimeout(callback) { const id = scheduled.size; scheduled.set(id, callback); return id; },
      clearTimeout(id) { scheduled.delete(id); }
    };
    vm.runInNewContext(source, env);
    const { ApiError, createApiClient } = env.module.exports;
    let finishBody, beginBody;
    const bodyStarted = new Promise(resolve => { beginBody = resolve; });
    const api = createApiClient({ fetchImpl: async (path, init) => {
      calls.push({ path, method: init.method, signal: init.signal });
      if (init.method !== "PUT") return {ok: true, status: 200, text: async () => "{broken"};
      return {ok: true, status: 200, text: () => new Promise((resolve, reject) => {
        finishBody = resolve;
        init.signal.addEventListener("abort", () => {
          const error = new Error("synthetic timeout");
          error.name = "AbortError";
          reject(error);
        }, { once: true });
        beginBody();
      })};
    }});
    const read = api.getResource("training-results", "fixture-read");
    const write = api.updateResource("training-results", "fixture-write", 3, { label: "Próba" });
    const rejected = assert.rejects(read, error => error instanceof ApiError &&
      error.status === 200 && error.message === "API returned invalid JSON");
    await bodyStarted;
    await rejected;
    assert.deepEqual([...scheduled.keys()], [1], "only the pending write should retain its deadline");
    assert.equal(calls[1].signal.aborted, false);
    if (receipt === "valid") {
      finishBody('{"version":4}');
      assert.equal((await write).version, 4);
    } else {
      const timedOut = assert.rejects(write, error => error instanceof ApiError &&
        error.status === 0 && error.code === "REQUEST_TIMEOUT");
      scheduled.get(1)();
      await timedOut;
      assert.equal(calls[0].signal.aborted, false);
    }
    assert.deepEqual([...scheduled.keys()], []);
    assert.deepEqual(calls.map(({path,method}) => [path,method]), [
      ["/api/v1/training-results/fixture-read", undefined],
      ["/api/v1/training-results/fixture-write", "PUT"],
    ]);
  });
}
