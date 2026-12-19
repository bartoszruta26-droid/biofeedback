"use strict";

const assert = require("node:assert/strict");
const { test } = require("node:test");
const { ApiError, createApiClient } = require("./api-client.js");
const marker = "\uFEFF";

test("a UTF-8 transport marker is not part of JSON but a marker inside a label is preserved", async () => {
  const fixture = { id: "fixture", label: marker + "tekst" + marker };
  const encoded = new TextEncoder().encode(marker + JSON.stringify(fixture));
  const api = createApiClient({ fetchImpl: async () => new Response(encoded) });
  assert.deepEqual(await api.getResource("game-results", "fixture"), fixture);
});

test("an interior marker outside a JSON value is not erased to make a successful read", async () => {
  const calls = [];
  const api = createApiClient({ fetchImpl: async (url) => {
    calls.push(url);
    const body = calls.length === 1 ? '{"id": ' + marker + '"fixture"}' : '{"id":"fixture"}';
    return new Response(new TextEncoder().encode(body));
  } });
  await assert.rejects(api.getResource("game-results", "fixture"), error =>
    error instanceof ApiError && error.status === 200 && /invalid JSON/.test(error.message));
  assert.equal(calls.length, 1, "the invalid response must not cause a transparent retry");
  assert.deepEqual(await api.getResource("game-results", "fixture"), { id: "fixture" });
  assert.deepEqual(calls, ["/api/v1/game-results/fixture", "/api/v1/game-results/fixture"]);
});
