/* Synthetic responses only; never connects to an API. */
const assert = require("node:assert/strict");
const test = require("node:test");
const { ApiError, createApiClient } = require("./api-client.js");

for (const kind of ["structured", "empty"]) {
  test("HTTP 507 " + kind + " rejects an update without replay", async () => {
    const calls = [];
    const detail = { message: "Brak miejsca w testowym zapisie", reason: "fixture" };
    const client = createApiClient({
      baseUrl: "https://example.invalid",
      fetchImpl: async (url, init) => {
        calls.push([url.pathname ?? new URL(url).pathname, init.method ?? "GET", init.body]);
        if (init.method === "PUT") {
          return new Response(kind === "structured" ? JSON.stringify(detail) : null, { status: 507 });
        }
        assert.equal(init.method ?? "GET", "GET", "never downgrade to a different write");
        return new Response(JSON.stringify({version: 9, title: "Potwierdzony stan"}));
      }
    });
    const draft = Object.freeze({title: "Nowy fikcyjny tytuł"});
    await assert.rejects(client.updateResource("training-results", "fixture", 9, draft), error => {
      assert.ok(error instanceof ApiError);
      assert.equal(error.status, 507);
      assert.equal(error.message, kind === "structured" ? detail.message : "API request failed");
      assert.deepEqual(error.payload, kind === "structured" ? detail : null);
      return true;
    });
    assert.equal(calls.length, 1);
    assert.deepEqual(JSON.parse(calls[0][2]), {expected_version: 9, record: draft});
    assert.deepEqual(await client.getResource("training-results", "fixture"),
                     {version: 9, title: "Potwierdzony stan"});
    assert.deepEqual(calls.map(([path, method]) => [path, method]), [
      ["/api/v1/training-results/fixture", "PUT"],
      ["/api/v1/training-results/fixture", "GET"]
    ]);
  });
}
