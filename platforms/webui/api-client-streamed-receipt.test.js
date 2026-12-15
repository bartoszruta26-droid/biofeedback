const assert = require("node:assert/strict");
const { test } = require("node:test");
const { ApiError, createApiClient } = require("./api-client.js");

function chunked(bytes, width, status = 200) {
  let index = 0;
  return new Response(new ReadableStream({
    pull(controller) {
      if (index >= bytes.length) { controller.close(); return; }
      const end = Math.min(index + width, bytes.length);
      controller.enqueue(bytes.slice(index, end));
      index = end;
    }
  }), { status, headers: { "Content-Type": "application/json" } });
}

test("a neutral JSON receipt preserves UTF-8 characters split across chunks", async () => {
  const fixture = { id: "fixture", label: "Łódź e\u0301 🟢 界" };
  const bytes = new TextEncoder().encode(JSON.stringify(fixture));
  for (const width of [1, 2, 5]) {
    const calls = [];
    const api = createApiClient({ fetchImpl: async (url, init) => {
      calls.push([url, init.method ?? "GET"]);
      return chunked(bytes, width);
    } });
    assert.deepEqual(await api.getResource("game-results", "fixture"), fixture);
    assert.deepEqual(calls, [["/api/v1/game-results/fixture", "GET"]]);
  }
});

test("an incomplete streamed write receipt is not replayed; a separate read remains usable", async () => {
  const fixture = { id: "fixture", label: "🟢" };
  const bytes = new TextEncoder().encode(JSON.stringify(fixture));
  const incomplete = bytes.slice(0, bytes.length - 4);
  const calls = [];
  const api = createApiClient({ fetchImpl: async (url, init) => {
    calls.push([url, init.method ?? "GET"]);
    return init.method === "PUT" ? chunked(incomplete, 1) : chunked(bytes, 1);
  } });
  await assert.rejects(api.updateResource("game-results", "fixture", 2, fixture), error => {
    assert.ok(error instanceof ApiError);
    assert.equal(error.status, 200);
    assert.match(error.message, /invalid JSON/);
    return true;
  });
  assert.equal(calls.length, 1);
  assert.deepEqual(await api.getResource("game-results", "fixture"), fixture);
  assert.deepEqual(calls, [
    ["/api/v1/game-results/fixture", "PUT"],
    ["/api/v1/game-results/fixture", "GET"]
  ]);
});
