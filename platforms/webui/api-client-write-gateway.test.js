const test = require("node:test");
const assert = require("node:assert/strict");
const { createApiClient, ApiError } = require("./api-client.js");

test("a gateway error does not replay a create whose result can be checked separately", async () => {
  const calls = [];
  const saved = { id: "fixture-result", label: "Fikcyjna próba" };
  const path = "/api/v1/training-results";
  const api = createApiClient({
    async fetchImpl(url, options) {
      calls.push([url, options.method ?? "GET"]);
      if (calls.length === 1) {
        assert.equal(url, path);
        assert.equal(options.method, "POST");
        assert.deepEqual(JSON.parse(options.body), { label: saved.label });
        return { ok: false, status: 502, text: async () => "<html>Fikcyjny komunikat</html>" };
      }
      assert.equal(url, path + "/" + saved.id);
      assert.equal(options.method ?? "GET", "GET");
      return { ok: true, status: 200, text: async () => JSON.stringify(saved) };
    }
  });

  await assert.rejects(api.createResource("training-results", { label: saved.label }), error => {
    assert.ok(error instanceof ApiError);
    assert.equal(error.status, 502);
    assert.equal(error.message, "API request failed");
    assert.equal(error.payload, null);
    return true;
  });
  assert.deepEqual(calls, [[path, "POST"]]);
  assert.deepEqual(await api.getResource("training-results", saved.id), saved);
  assert.deepEqual(calls, [[path, "POST"], [path + "/" + saved.id, "GET"]]);
});
