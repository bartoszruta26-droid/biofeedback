"use strict";

const assert = require("node:assert/strict");
const test = require("node:test");
const { ApiError, createApiClient } = require("./api-client.js");

test("an unreadable write receipt is not a success or a second write", async () => {
  const calls = [];
  let releaseBody, reachedBody;
  const bodyReached = new Promise(resolve => { reachedBody = resolve; });
  const api = createApiClient({
    fetchImpl: async (url, init) => {
      calls.push([url, init.method ?? "GET"]);
      if (init.method === "PUT") {
        return { ok: true, status: 200, text() {
          return new Promise((resolve, reject) => {
            releaseBody = () => reject(new Error("synthetic read interruption"));
            reachedBody();
          });
        } };
      }
      return { ok: true, status: 200, text: async () => JSON.stringify({ ready: true }) };
    }
  });

  const write = api.updateResource("training-sessions", "fixture", 2, { label: "draft" });
  const rejected = assert.rejects(write, error => error instanceof ApiError &&
    error.status === 0 && error.message === "API is unavailable");
  await bodyReached;
  assert.deepEqual(await api.getStatus(), { ready: true });
  releaseBody();
  await rejected;
  assert.deepEqual(calls, [
    ["/api/v1/training-sessions/fixture", "PUT"],
    ["/api/v1/status", "GET"]
  ]);
});
