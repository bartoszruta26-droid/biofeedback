"use strict";

const assert = require("node:assert/strict");
const test = require("node:test");
const { ApiError, createApiClient } = require("./api-client.js");

test("a rejected draft does not overwrite the confirmation of another create", async () => {
  const calls = [];
  const client = createApiClient({
    fetchImpl(url, options) {
      return new Promise(resolve => {
        calls.push({ url, method: options.method, request: JSON.parse(options.body), resolve });
      });
    }
  });

  const failure = client.createResource("training-results", { label: "Fikcyjna wersja A" });
  const valid = client.createResource("training-results", { label: "Fikcyjna wersja B" });
  const detail = { message: "Fikcyjny błąd pola", fields: { label: "brak potwierdzenia" } };
  const failed = assert.rejects(failure, error => {
    assert.ok(error instanceof ApiError);
    assert.equal(error.status, 422);
    assert.equal(error.message, detail.message);
    assert.deepEqual(error.payload, detail);
    return true;
  });
  assert.deepEqual(calls.map(({url,method,request}) => [url,method,request]), [
    ["/api/v1/training-results", "POST", { label: "Fikcyjna wersja A" }],
    ["/api/v1/training-results", "POST", { label: "Fikcyjna wersja B" }]
  ]);

  const receipt = { id: "fixture-B", version: 1 };
  calls[1].resolve({ status: 201, ok: true, text: async () => JSON.stringify(receipt) });
  assert.deepEqual(await valid, receipt);
  calls[0].resolve({ status: 422, ok: false, text: async () => JSON.stringify(detail) });
  await failed;
  assert.equal(calls.length, 2, "the rejected request is not replayed");
});
