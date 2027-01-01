"use strict";

const assert = require("node:assert/strict");
const fs = require("node:fs");
const test = require("node:test");
const vm = require("node:vm");

test("a request deadline does not cancel a sibling using the same caller signal", async () => {
  const timers = new Map(), transports = new Map();
  let nextTimer = 0;
  const sandbox = {module: {exports: {}}, AbortController,
    setTimeout(task) { timers.set(++nextTimer, task); return nextTimer; },
    clearTimeout(id) { timers.delete(id); },
  };
  vm.runInNewContext(fs.readFileSync(require.resolve("./api-client.js"), "utf8"), sandbox);
  const api = sandbox.module.exports.createApiClient({
    fetchImpl(path, init) {
      return new Promise((resolve, reject) => {
        transports.set(path, {signal: init.signal, resolve});
        init.signal.addEventListener("abort", () => {
          const error = new Error("fictional transport canceled");
          error.name = "AbortError";
          reject(error);
        }, {once: true});
      });
    },
  });
  const caller = new AbortController();
  const outcome = promise => promise.then(value => ({value}), error => ({error}));
  const first = outcome(api.request("/fixture/first", {signal: caller.signal}));
  const second = outcome(api.request("/fixture/second", {signal: caller.signal}));
  const independent = outcome(api.request("/fixture/third"));
  assert.equal(timers.size, 3);

  timers.get(1)();
  assert.equal((await first).error.code, "REQUEST_TIMEOUT");
  assert.equal(caller.signal.aborted, false);
  assert.equal(transports.get("/fixture/second").signal.aborted, false);
  assert.equal(transports.get("/fixture/third").signal.aborted, false);
  assert.deepEqual([...timers.keys()], [2,3]);

  caller.abort();
  const cancelled = (await second).error;
  assert.equal(cancelled.status, 0);
  assert.equal(cancelled.code, undefined);
  assert.equal(transports.get("/fixture/third").signal.aborted, false);
  transports.get("/fixture/third").resolve({
    status: 200, ok: true, text: async () => '{"result":"independent"}',
  });
  assert.equal((await independent).value.result, "independent");
  assert.equal(timers.size, 0);
});
