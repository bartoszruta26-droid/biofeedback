"use strict";

const assert = require("node:assert/strict");
const { test } = require("node:test");
const { createApiClient } = require("./api-client.js");

test("reading and updating the same synthetic resource encode its literal label once", async () => {
  const fixtures = [
    ["Próba #1 + 50%", "Pr%C3%B3ba%20%231%20%2B%2050%25"],
    ["Próba%20B", "Pr%C3%B3ba%2520B"],
    ["Próba B", "Pr%C3%B3ba%20B"],
  ];
  const expectedRoot = "/fixture/api/v1/training-results/";
  const transport = [];
  const api = createApiClient({
    baseUrl: "/fixture/",
    fetchImpl: async (path, init) => {
      const method = init.method ?? "GET";
      transport.push({ path, method, body: init.body });
      return { ok: true, status: 200,
        text: async () => JSON.stringify({ result: method === "GET" ? "read" : "updated" }) };
    },
  });
  for (const [label, segment] of fixtures) {
    assert.deepEqual(await api.getResource("training-results", label), { result: "read" });
    assert.deepEqual(await api.updateResource("training-results", label, 8, { score: 0 }),
      { result: "updated" });
    const [read, write] = transport.slice(-2);
    assert.equal(read.method, "GET");
    assert.equal(read.body, undefined);
    assert.equal(write.method, "PUT");
    assert.equal(read.path, expectedRoot + segment);
    assert.equal(write.path, read.path);
    assert.equal(decodeURIComponent(write.path.slice(expectedRoot.length)), label);
    assert.deepEqual(JSON.parse(write.body), { expected_version: 8, record: { score: 0 } });
  }
  assert.equal(new Set(transport.map(item => item.path)).size, fixtures.length);
  assert.equal(transport.length, fixtures.length * 2);
});
