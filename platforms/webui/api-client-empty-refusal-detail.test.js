const assert = require("node:assert/strict");
const { test } = require("node:test");
const { ApiError, createApiClient } = require("./api-client.js");

test("a refusal with no usable detail keeps its HTTP status and a readable message", async () => {
  const draft = Object.freeze({ title: "Fikcyjna próba" });
  const fixtures = [
    { detail: { message: " \t\n", code: "synthetic-422" }, expected: "API request failed" },
    { detail: { message: 0, code: "synthetic-422" }, expected: "API request failed" },
    { detail: null, expected: "API request failed" },
    { detail: { message: "Nie zapisano próby.", code: "synthetic-422" }, expected: "Nie zapisano próby." }
  ];
  for (const {detail,expected} of fixtures) {
    const calls = [];
    const api = createApiClient({ fetchImpl: async (url, init) => {
      const method = init.method ?? "GET";
      calls.push([url, method, init.body ? JSON.parse(init.body) : undefined]);
      return method === "PUT"
        ? new Response(JSON.stringify(detail), { status: 422 })
        : new Response(JSON.stringify(draft), { status: 200 });
    } });
    const url = "/api/v1/game-results/fixture";
    await assert.rejects(api.updateResource("game-results","fixture",3,draft), error => {
      assert.ok(error instanceof ApiError);
      assert.equal(error.status,422);
      assert.equal(error.message,expected);
      if (detail!==null) assert.deepEqual(error.payload,detail);
      return true;
    });
    assert.deepEqual(calls,[[url,"PUT",{expected_version:3,record:draft}]]);
    assert.deepEqual(await api.getResource("game-results","fixture"),draft);
    assert.deepEqual(calls.map(call=>call[1]),["PUT","GET"]);
  }
});
