const assert = require("node:assert/strict");
const { test } = require("node:test");
const { createApiClient } = require("./api-client.js");

for (const body of ["", '{"state":"pending"}']) {
  test("an accepted update does not synthesize a saved record or repeat the write: " + (body ? "pending" : "empty"), async () => {
    const calls = [];
    const path = "/api/v1/training-results/fixture";
    const old = { id: "fixture", version: 2, label: "Fikcyjny stary wpis" };
    const newer = { ...old, version: 3, label: "Fikcyjny nowy wpis" };
    const replies = [
      { ok: true, status: 202, text: async () => body },
      { ok: true, status: 200, text: async () => JSON.stringify(old) },
      { ok: true, status: 200, text: async () => JSON.stringify(newer) }
    ];
    const api = createApiClient({
      async fetchImpl(url, init) {
        calls.push([url, init.method ?? "GET"]);
        assert.equal(url, path);
        if (calls.length === 1) {
          assert.equal(init.method, "PUT");
          assert.deepEqual(JSON.parse(init.body), {
            expected_version: 2, record: { label: newer.label }
          });
        } else {
          assert.equal(init.method ?? "GET", "GET");
        }
        assert.ok(replies.length, "client must not retry or poll automatically");
        return replies.shift();
      }
    });
    const accepted = await api.updateResource("training-results", "fixture", 2, { label: newer.label });
    assert.deepEqual(accepted, body ? { state: "pending" } : null);
    assert.deepEqual(calls, [[path, "PUT"]]);
    assert.deepEqual(await api.getResource("training-results", "fixture"), old);
    assert.deepEqual(await api.getResource("training-results", "fixture"), newer);
    assert.deepEqual(calls, [[path, "PUT"], [path, "GET"], [path, "GET"]]);
  });
}
