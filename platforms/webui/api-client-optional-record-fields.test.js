const assert = require("node:assert/strict");
const { test } = require("node:test");
const { createApiClient } = require("./api-client.js");

for (const includeOptional of [true, false]) {
  test("versioned draft " + (includeOptional ? "preserves explicit nested null" : "does not add an omitted nested field"), async () => {
    const expected = includeOptional
      ? { fixtureMeta: { note: null, tags: [] } }
      : { fixtureMeta: { tags: [] } };
    const draft = Object.freeze({
      fixtureMeta: Object.freeze({ ...expected.fixtureMeta, tags: Object.freeze([]) })
    });
    const calls = [];
    let wire;
    const api = createApiClient({
      baseUrl: "https://fixture.invalid",
      fetchImpl: async (url, options) => {
        const method = options.method || "GET";
        calls.push([method, url]);
        if (method === "PUT") wire = JSON.parse(options.body);
        return { ok: true, status: 200, text: async () => JSON.stringify(wire.record) };
      }
    });
    const path = "https://fixture.invalid/api/v1/game-results/sample";
    assert.deepEqual(await api.updateResource("game-results", "sample", 4, draft), expected);
    assert.deepEqual(wire, { expected_version: 4, record: expected });
    const fresh = await api.getResource("game-results", "sample");
    assert.deepEqual(fresh, expected);
    assert.equal(Object.hasOwn(fresh.fixtureMeta, "note"), includeOptional);
    assert.deepEqual(calls, [["PUT", path], ["GET", path]]);
  });
}
