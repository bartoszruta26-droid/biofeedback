"use strict";

const assert = require("node:assert/strict");
const test = require("node:test");
const { createApiClient, ApiError } = require("./api-client.js");

test("HTTP 408 and a local deadline remain distinguishable in status reads", { timeout: 2000 }, async () => {
  const requests = [];
  const api = createApiClient({
    baseUrl: "https://fixture.invalid",
    requestTimeoutMs: 20,
    fetchImpl(url, {signal}) {
      requests.push(url);
      if (requests.length === 1) {
        return Promise.resolve(new Response(JSON.stringify({message: "Fixture server deadline"}), {
          status: 408,
          headers: {"Content-Type": "application/json"},
        }));
      }
      if (requests.length === 2) {
        return new Promise((_, reject) => {
          const abort = () => reject(new DOMException("Fixture abort", "AbortError"));
          if (signal.aborted) abort();
          else signal.addEventListener("abort", abort, {once: true});
        });
      }
      return Promise.resolve(new Response(JSON.stringify({ready: true})));
    },
  });
  await assert.rejects(api.getStatus(), error => {
    assert.ok(error instanceof ApiError);
    assert.equal(error.status, 408);
    assert.equal(error.code, undefined);
    assert.equal(error.message, "Fixture server deadline");
    return true;
  });
  assert.equal(requests.length, 1, "no automatic retry after HTTP 408");

  await assert.rejects(api.getStatus(), error => {
    assert.ok(error instanceof ApiError);
    assert.equal(error.status, 0);
    assert.equal(error.code, "REQUEST_TIMEOUT");
    return true;
  });
  assert.equal(requests.length, 2, "no automatic retry after a local deadline");

  assert.deepEqual(await api.getStatus(), {ready: true});
  assert.deepEqual(requests, Array(3).fill("https://fixture.invalid/api/v1/status"));
});
