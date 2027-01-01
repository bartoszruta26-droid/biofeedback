"use strict";

const assert = require("node:assert/strict");
const test = require("node:test");
const { ApiError, createApiClient } = require("./api-client.js");

for (const oldStatus of [200, 404]) {
  test("a pending read of the same item keeps its own response (earlier HTTP " + oldStatus + ")", async () => {
    const calls = [];
    const completed = [];
    const earlier = oldStatus === 200
      ? { id: "fixture", version: 3, label: "Starszy przykład" }
      : { message: "Brak przykładu w poprzednim odczycie" };
    const recent = { id: "fixture", version: 4, label: "Nowszy przykład" };
    const api = createApiClient({ fetchImpl(url, init) {
      return new Promise(resolve => calls.push({
        url, method: init.method ?? "GET",
        respond(status, payload) {
          resolve({ status, ok: status === 200, text: async () => JSON.stringify(payload) });
        }
      }));
    } });

    const one = api.getResource("game-results", "fixture").then(
      value => { completed.push("earlier"); return { value }; },
      error => { completed.push("earlier"); return { error }; }
    );
    const two = api.getResource("game-results", "fixture").then(
      value => { completed.push("recent"); return { value }; },
      error => { completed.push("recent"); return { error }; }
    );
    try {
      assert.deepEqual(calls.map(({ url, method }) => [url, method]),
        Array(2).fill(["/api/v1/game-results/fixture", "GET"]));
      calls[1].respond(200, recent);
      assert.deepEqual(await two, { value: recent });
      assert.deepEqual(completed, ["recent"]);

      calls[0].respond(oldStatus, earlier);
      const old = await one;
      if (oldStatus === 200) assert.deepEqual(old, { value: earlier });
      else {
        assert.ok(old.error instanceof ApiError);
        assert.equal(old.error.status, 404);
        assert.deepEqual(old.error.payload, earlier);
      }
      assert.deepEqual(completed, ["recent", "earlier"]);
      assert.equal(calls.length, 2, "no implicit retry, cache replacement or write");
    } finally {
      calls.forEach(call => call.respond(200, recent));
      await Promise.allSettled([one, two]);
    }
  });
}
