"use strict";

const assert = require("node:assert/strict");
const test = require("node:test");
const { createApiClient } = require("./api-client.js");

test("plain request headers keep an explicit Accept field regardless of spelling", async () => {
  for (const field of ["accept", "ACCEPT", "aCcEpT", "Accept"]) {
    const headers = Object.freeze({ [field]: "text/plain", "X-Fixture": "synthetic" });
    const calls = [];
    const api = createApiClient({
      fetchImpl: async (url, init) => {
        calls.push({ url, headers: new Headers(init.headers), plain: init.headers });
        return {ok: true, status: 200, text: async () => '{"ready":true}'};
      }
    });
    assert.deepEqual(await api.request("/api/v1/status", { method: "GET", headers }), { ready: true });
    assert.deepEqual(await api.getStatus(), { ready: true });
    assert.equal(calls.length, 2);
    assert.deepEqual(calls.map(call => call.url), ["/api/v1/status", "/api/v1/status"]);
    assert.equal(calls[0].headers.get("accept"), "text/plain", field);
    assert.equal(calls[0].headers.get("x-fixture"), "synthetic");
    assert.equal(calls[1].headers.get("accept"), "application/json");
    assert.equal(calls[1].headers.get("x-fixture"), null);
    assert.notEqual(calls[0].plain, headers);
    assert.deepEqual(headers, { [field]: "text/plain", "X-Fixture": "synthetic" });
  }
});
