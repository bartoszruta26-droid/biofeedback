const assert = require("node:assert/strict");
const test = require("node:test");
const { ApiError, createApiClient } = require("./api-client.js");

test("a withdrawn record is not reported as a successful delete or as an empty collection", async () => {
  const requests = [];
  const notice = {message: "Fikcyjny wpis został już wycofany"};
  const other = {id: "separate-fixture", version: 3};
  const api = createApiClient({
    async fetchImpl(url, init) {
      requests.push([url, init.method || "GET", init.body ? JSON.parse(init.body) : null]);
      if (init.method === "DELETE") {
        return {ok: false, status: 410, text: async () => JSON.stringify(notice)};
      }
      return {ok: true, status: 200, text: async () => JSON.stringify([other])};
    }
  });

  await assert.rejects(api.deleteResource("training-sessions", "fixture gone", 9), error =>
    error instanceof ApiError && error.status === 410 && error.message === notice.message);
  assert.deepEqual(requests, [
    ["/api/v1/training-sessions/fixture%20gone", "DELETE", {expected_version: 9}]
  ]);
  assert.deepEqual(await api.listResources("training-sessions"), [other]);
  assert.deepEqual(requests[1], ["/api/v1/training-sessions", "GET", null]);
  assert.equal(requests.length, 2);
});
