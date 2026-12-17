const assert = require("node:assert/strict");
const { test } = require("node:test");
const { createApiClient } = require("./api-client.js");

test("read, update and delete address the same encoded synthetic record identifier", async () => {
  const identifier = "próba 50%";
  const expected = "/fixture/api/v1/training-results/pr%C3%B3ba%2050%25";
  const calls = [];
  const api = createApiClient({
    baseUrl: "/fixture/",
    async fetchImpl(url, init) {
      const method = init.method ?? "GET";
      calls.push([url, method, init.body ? JSON.parse(init.body) : null]);
      if (method === "DELETE") return { ok: true, status: 204, text: async () => "" };
      const response = { id: identifier, version: method === "GET" ? 1 : 2 };
      return { ok: true, status: 200, text: async () => JSON.stringify(response) };
    }
  });
  assert.deepEqual(await api.getResource("training-results", identifier), { id: identifier, version: 1 });
  assert.deepEqual(await api.updateResource("training-results", identifier, 1, { label: "fixture" }),
    { id: identifier, version: 2 });
  assert.equal(await api.deleteResource("training-results", identifier, 2), null);
  assert.deepEqual(calls, [
    [expected, "GET", null],
    [expected, "PUT", { expected_version: 1, record: { label: "fixture" } }],
    [expected, "DELETE", { expected_version: 2 }]
  ]);
});
