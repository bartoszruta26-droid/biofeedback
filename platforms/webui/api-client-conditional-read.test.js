"use strict";

const assert = require("node:assert/strict");
const test = require("node:test");
const { ApiError, createApiClient } = require("./api-client.js");

test("a bodyless conditional read is not fresh data and does not settle a pending write", async () => {
  const calls = [];
  let releaseWrite;
  const queuedWrite = new Promise(resolve => { releaseWrite = resolve; });
  const url = "/api/v1/game-results/fixture-a";
  const draft = { label: "Fikcyjna wersja" };
  const existing = { id: "fixture-a", version: 3, label: "Fikcyjny zapis" };
  const saved = { id: "fixture-b", version: 8, label: draft.label };
  const api = createApiClient({
    fetchImpl(path, init) {
      calls.push([path, init.method || "GET", init.headers["If-None-Match"]]);
      if (init.method === "PUT") return queuedWrite;
      if (init.headers["If-None-Match"]) return Promise.resolve(new Response(null, {
        status: 304, headers: { ETag: '"fixture-v3"' }
      }));
      return Promise.resolve(new Response(JSON.stringify(existing), { status: 200 }));
    },
  });
  const write = api.updateResource("game-results", "fixture-b", 7, draft);
  const completed = [];
  const observedWrite = write.then(value => { completed.push(value); return value; });
  try {
    await assert.rejects(api.request(url, { headers: { "If-None-Match": '"fixture-v3"' } }),
      error => error instanceof ApiError && error.status === 304 && error.payload === null);
    assert.deepEqual(completed, []);
    assert.deepEqual(calls, [
      ["/api/v1/game-results/fixture-b", "PUT", undefined],
      [url, "GET", '"fixture-v3"'],
    ]);
    assert.deepEqual(await api.getResource("game-results", "fixture-a"), existing);
    assert.deepEqual(calls[2], [url, "GET", undefined]);
    assert.equal(calls.length, 3);
    assert.deepEqual(completed, []);
  } finally {
    releaseWrite(new Response(JSON.stringify(saved), { status: 200 }));
    await observedWrite;
  }
  assert.deepEqual(completed, [saved]);
});
