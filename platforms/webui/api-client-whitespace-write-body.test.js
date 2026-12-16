const test = require("node:test");
const assert = require("node:assert/strict");
const { ApiError, createApiClient } = require("./api-client.js");

test("a whitespace-only write response is not mistaken for an empty HTTP 204", async () => {
  const calls = [];
  const replies = [
    new Response(" \r\n\t", {status:200, headers:{"content-type":"application/json"}}),
    new Response(null, {status:204}),
    new Response('{"items":[{"id":"fixture","version":8}]}', {status:200}),
  ];
  const api = createApiClient({
    fetchImpl: async (url, init) => {
      calls.push([init.method ?? "GET", url, init.body]);
      assert.ok(replies.length, "no automatic retries");
      return replies.shift();
    },
  });
  const endpoint = "/api/v1/training-sessions/fixture";
  const record = {label:"Synthetic entry"};
  await assert.rejects(api.updateResource("training-sessions", "fixture", 7, record),
    error => error instanceof ApiError && error.status === 200 && /invalid JSON/.test(error.message));
  assert.deepEqual(calls, [["PUT",endpoint,JSON.stringify({expected_version:7,record})]]);

  // The caller explicitly sends a separate fixture write; HTTP 204 has no object.
  assert.equal(await api.updateResource("training-sessions", "fixture", 8, record), null);
  assert.deepEqual(await api.listResources("training-sessions"), {items:[{id:"fixture",version:8}]});
  assert.deepEqual(calls, [
    ["PUT",endpoint,JSON.stringify({expected_version:7,record})],
    ["PUT",endpoint,JSON.stringify({expected_version:8,record})],
    ["GET","/api/v1/training-sessions",undefined],
  ]);
});
