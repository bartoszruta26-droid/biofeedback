"use strict";

const assert = require("node:assert/strict");
const test = require("node:test");
const { createApiClient } = require("./api-client.js");

const receipt = marker => ({
  ok: true, status: 200, text: async () => JSON.stringify({ marker })
});

test("parallel requests keep caller options and headers isolated", async () => {
  const headers = { Accept: "application/json; profile=synthetic", "X-Fixture": "shared" };
  const writeInit = Object.freeze({ method: "PUT", headers, body: '{"label":"synthetic"}' });
  const readInit = Object.freeze({ method: "GET", headers });
  const calls = [];
  let release;
  const waiting = new Promise(resolve => { release = resolve; });
  const api = createApiClient({
    fetchImpl(path, init) {
      calls.push({ path, init, starting: { ...init.headers } });
      if (init.method === "PUT") {
        init.headers["X-Fixture"] = "transport-local";
        init.headers["X-Added"] = "write-only";
        return waiting;
      }
      return Promise.resolve(receipt("read"));
    }
  });

  const write = api.request("/api/v1/training-sessions/fixture", writeInit);
  try {
    assert.deepEqual(await api.request("/api/v1/status", readInit), { marker: "read" });
  } finally {
    release(receipt("write"));
    await write;
  }
  assert.deepEqual(await write, { marker: "write" });
  assert.equal(calls.length, 2);
  assert.deepEqual(calls.map(x => x.path), ["/api/v1/training-sessions/fixture", "/api/v1/status"]);
  assert.deepEqual(calls.map(x => x.starting), [
    { Accept: "application/json; profile=synthetic", "X-Fixture": "shared" },
    { Accept: "application/json; profile=synthetic", "X-Fixture": "shared" }
  ]);
  assert.notEqual(calls[0].init.headers, calls[1].init.headers);
  assert.equal(calls[0].init.body, '{"label":"synthetic"}');
  assert.equal(Object.hasOwn(calls[1].init, "body"), false);
  assert.equal(Object.hasOwn(writeInit, "signal"), false);
  assert.equal(Object.hasOwn(readInit, "signal"), false);
  assert.equal(Object.hasOwn(headers, "X-Added"), false);
  assert.equal(headers["X-Fixture"], "shared");
});
