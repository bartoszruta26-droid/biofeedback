"use strict";

const assert = require("node:assert/strict");
const test = require("node:test");
const { createApiClient } = require("./api-client.js");

test("an invalid nested value does not send an update or disturb a valid update already pending", async () => {
  const calls = [];
  let finishPending;
  const pendingResponse = new Promise(resolve => { finishPending = resolve; });
  const reply = (version) => ({
    ok: true, status: 200, text: async () => JSON.stringify({ version })
  });
  const api = createApiClient({
    fetchImpl: (path, init) => {
      calls.push({ path, method: init.method, body: JSON.parse(init.body) });
      return calls.length === 1 ? pendingResponse : Promise.resolve(reply(9));
    },
  });
  const first = api.updateResource("training-sessions", "synthetic-a", 3, { label: "first" });
  try {
    assert.throws(() => api.updateResource("training-sessions", "synthetic-b", 8, {
      settings: [{ count: 1n }],
    }), TypeError);
    assert.deepEqual(calls, [{
      path: "/api/v1/training-sessions/synthetic-a", method: "PUT",
      body: { expected_version: 3, record: { label: "first" } },
    }], "the second request must not be sent with missing or coerced data");
  } finally {
    finishPending(reply(4));
    await first;
  }
  assert.deepEqual(await first, { version: 4 });
  const corrected = { settings: [{ count: 1 }] };
  assert.deepEqual(await api.updateResource("training-sessions", "synthetic-b", 8, corrected),
    { version: 9 });
  assert.equal(calls.length, 2, "only the explicit corrected update may be sent");
  assert.deepEqual(calls[1], {
    path: "/api/v1/training-sessions/synthetic-b", method: "PUT",
    body: { expected_version: 8, record: corrected },
  });
});
