const assert = require("node:assert/strict");
const test = require("node:test");
const { createApiClient } = require("./api-client.js");

function callerSignal() {
  const listeners = new Set();
  return {
    listeners,
    aborted: false,
    addEventListener(type, callback) { if (type === "abort") listeners.add(callback); },
    removeEventListener(type, callback) { if (type === "abort") listeners.delete(callback); },
    abort() {
      this.aborted = true;
      for (const callback of [...listeners]) callback();
    }
  };
}

test("settled reads and writes release only their own caller abort listener", async () => {
  const shared = callerSignal();
  const transported = new Map();
  const client = createApiClient({
    fetchImpl(path, init) {
      transported.set(path, init.signal);
      if (path === "/fixture/in-flight") {
        return new Promise((_, reject) => {
          init.signal.addEventListener("abort", () => {
            const error = new Error("caller canceled fixture read");
            error.name = "AbortError";
            reject(error);
          }, { once: true });
        });
      }
      if (path === "/fixture/read") {
        return Promise.resolve({ ok: true, status: 200, text: async () => '{"test":true}' });
      }
      if (path === "/fixture/body-failure") {
        return Promise.resolve({ ok: true, status: 200, text: async () => { throw Error("fixture body"); } });
      }
      return Promise.resolve({
        ok: false, status: 409, text: async () => '{"message":"Synthetic revision conflict"}'
      });
    }
  });

  const active = assert.rejects(client.request("/fixture/in-flight", { signal: shared }),
    error => error.status === 0 && error.code !== "REQUEST_TIMEOUT");
  try {
    const [activeListener] = shared.listeners;
    assert.ok(activeListener);
    assert.deepEqual(await client.request("/fixture/read", { signal: shared }), { test: true });
    assert.deepEqual([...shared.listeners], [activeListener]);
    await assert.rejects(client.request("/fixture/body-failure", { signal: shared }), { name: "ApiError" });
    assert.deepEqual([...shared.listeners], [activeListener]);
    await assert.rejects(client.request("/fixture/write-conflict", { signal: shared, method: "PUT" }),
      { name: "ApiError", status: 409 });
    assert.deepEqual([...shared.listeners], [activeListener]);

  } finally {
    shared.abort();
    await active;
  }
  assert.equal(shared.listeners.size, 0);
  assert.equal(transported.get("/fixture/in-flight").aborted, true);
  for (const path of ["/fixture/read", "/fixture/body-failure", "/fixture/write-conflict"]) {
    assert.equal(transported.get(path).aborted, false);
  }
});
