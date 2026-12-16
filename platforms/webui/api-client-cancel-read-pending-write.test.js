const assert = require("node:assert/strict");
const test = require("node:test");
const { ApiError, createApiClient } = require("./api-client.js");

test("cancelling a read does not interrupt a parallel write receipt", { timeout: 2000 }, async () => {
  const readCaller = new AbortController();
  const requests = [];
  let openRead, openWrite;
  const readStarted = new Promise(resolve => { openRead = resolve; });
  const writeStarted = new Promise(resolve => { openWrite = resolve; });
  let finishWrite;
  let writeAborted = false;
  const api = createApiClient({
    requestTimeoutMs: 1000,
    async fetchImpl(url, init) {
      requests.push({ url, method: init.method || "GET", signal: init.signal, body: init.body });
      const isWrite = init.method === "POST";
      return {
        ok: true, status: isWrite ? 201 : 200,
        text: () => new Promise((resolve, reject) => {
          init.signal.addEventListener("abort", () => {
            if (isWrite) writeAborted = true;
            reject(Object.assign(new Error("fixture cancellation"), { name: "AbortError" }));
          }, { once: true });
          if (isWrite) {
            finishWrite = () => resolve('{"id":"fixture","version":1}');
            openWrite();
          } else {
            openRead();
          }
        })
      };
    }
  });
  const read = api.request("/api/v1/status", { signal: readCaller.signal }).then(
    value => ({ value }), error => ({ error }));
  const write = api.createResource("training-sessions", { title: "Próba" }).then(
    value => ({ value }), error => ({ error }));
  await Promise.all([readStarted, writeStarted]);
  readCaller.abort();
  const interrupted = await read;
  finishWrite();
  const receipt = await write;

  assert.ok(interrupted.error instanceof ApiError);
  assert.equal(interrupted.error.code, undefined);
  assert.equal(requests[0].signal.aborted, true);
  assert.equal(writeAborted, false);
  assert.equal(requests[1].signal.aborted, false);
  assert.deepEqual(receipt, { value: { id: "fixture", version: 1 } });
  assert.deepEqual(requests.map(r => [r.url, r.method]), [
    ["/api/v1/status", "GET"], ["/api/v1/training-sessions", "POST"]
  ]);
  assert.deepEqual(JSON.parse(requests[1].body), { title: "Próba" });
});
