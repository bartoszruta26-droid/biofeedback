"use strict";

const assert = require("node:assert/strict");
const test = require("node:test");
const { ApiError, createApiClient } = require("./api-client.js");

test("parallel clients with the same synthetic record keep their routes and outcomes separate", { timeout: 1000 }, async () => {
  const calls = [];
  let supplyOld, markOldReached;
  const oldReached = new Promise(resolve => { markOldReached = resolve; });
  const fakeResponse = (status, body) => ({
    ok: status >= 200 && status < 300, status, text: async () => JSON.stringify(body)
  });
  const left = createApiClient({
    baseUrl: "https://left.invalid/workbench/",
    fetchImpl: async (url, init) => {
      calls.push(["left", url, init.method ?? "GET", init.body && JSON.parse(init.body)]);
      if (init.method === "PUT") {
        return new Promise(resolve => {
          supplyOld = () => resolve(fakeResponse(409, { message: "left conflict" }));
          markOldReached();
        });
      }
      return fakeResponse(200, { label: "left saved value" });
    }
  });
  const right = createApiClient({
    baseUrl: "https://right.invalid/review",
    fetchImpl: async (url, init) => {
      calls.push(["right", url, init.method ?? "GET", init.body && JSON.parse(init.body)]);
      return fakeResponse(200, { label: "right saved value" });
    }
  });
  const leftWrite = left.updateResource("training-sessions", "sample", 4, { label: "left draft" });
  const leftRejected = assert.rejects(leftWrite, error => error instanceof ApiError &&
    error.status === 409 && error.message === "left conflict");
  await oldReached;
  try {
    assert.deepEqual(await right.updateResource("training-sessions", "sample", 9, { label: "right draft" }),
      { label: "right saved value" });
  } finally {
    supplyOld();
    await leftRejected;
  }
  assert.deepEqual(await left.getResource("training-sessions", "sample"), { label: "left saved value" });
  assert.deepEqual(await right.getResource("training-sessions", "sample"), { label: "right saved value" });
  assert.deepEqual(calls, [
    ["left", "https://left.invalid/workbench/api/v1/training-sessions/sample", "PUT",
      { expected_version: 4, record: { label: "left draft" } }],
    ["right", "https://right.invalid/review/api/v1/training-sessions/sample", "PUT",
      { expected_version: 9, record: { label: "right draft" } }],
    ["left", "https://left.invalid/workbench/api/v1/training-sessions/sample", "GET", undefined],
    ["right", "https://right.invalid/review/api/v1/training-sessions/sample", "GET", undefined]
  ]);
});
