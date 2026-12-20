"use strict";

const assert = require("node:assert/strict");
const test = require("node:test");
const { ApiError, createApiClient } = require("./api-client.js");

test("cancelling an unconfirmed update does not abort an independent read", { timeout: 2000 }, async () => {
  const writeCaller = new AbortController();
  const calls = [];
  let writing, reading, completeRead;
  const writeStarted = new Promise(resolve => { writing = resolve; });
  const readStarted = new Promise(resolve => { reading = resolve; });
  const api = createApiClient({
    requestTimeoutMs: 1800,
    async fetchImpl(url, init) {
      calls.push({ url, method: init.method || "GET", signal: init.signal });
      const write = init.method === "PUT";
      return {
        ok: true, status: 200,
        text: () => new Promise((resolve, reject) => {
          init.signal.addEventListener("abort", () =>
            reject(Object.assign(new Error("synthetic transport abort"), {name: "AbortError"})),
            {once: true});
          if (write) writing();
          else {
            completeRead = () => resolve('{"state":"ready"}');
            reading();
          }
        })
      };
    }
  });

  const writeResult = assert.rejects(api.request("/api/v1/training-sessions/fixture", {
    method: "PUT", signal: writeCaller.signal,
    body: '{"expected_version":1,"record":{"title":"Próba"}}'
  }), error => {
    assert.ok(error instanceof ApiError);
    assert.equal(error.status, 0);
    assert.notEqual(error.code, "REQUEST_TIMEOUT");
    return true;
  });
  const readResult = api.getStatus();
  await Promise.all([writeStarted, readStarted]);
  writeCaller.abort();
  await writeResult;
  assert.equal(calls[0].signal.aborted, true);
  assert.equal(calls[1].signal.aborted, false);
  completeRead();
  assert.deepEqual(await readResult, {state: "ready"});
  assert.deepEqual(calls.map(({url, method}) => [url, method]), [
    ["/api/v1/training-sessions/fixture", "PUT"], ["/api/v1/status", "GET"],
  ]);
});
