const test = require("node:test");
const assert = require("node:assert/strict");
const { ApiError, createApiClient } = require("./api-client.js");

test("reusing a nested draft does not change either pending update body", { timeout: 1000 }, async () => {
  const calls = [];
  const resolutions = [];
  const api = createApiClient({
    fetchImpl: (path, init) => new Promise(resolve => {
      // Read init.body only after all edits, as a deferred transport would.
      calls.push({ path, init });
      resolutions.push((status, payload) => resolve({
        status, ok: status < 300, text: async () => JSON.stringify(payload)
      }));
    }),
  });
  const draft = { steps: [{ name: "Próba A", repetitions: [0] }], note: "" };
  const path = "/api/v1/training-sessions/fixture-draft";
  const first = api.updateResource("training-sessions", "fixture-draft", 4, draft);
  const conflict = { message: "Synthetic stale draft", current_version: 6 };
  const rejected = assert.rejects(first, error => {
    assert.ok(error instanceof ApiError);
    assert.equal(error.status, 409);
    assert.deepEqual(error.payload, conflict);
    return true;
  });
  draft.steps[0].name = "Próba B";
  draft.steps[0].repetitions.push(2);
  draft.note = "Szkic B";
  const second = api.updateResource("training-sessions", "fixture-draft", 5, draft);
  draft.steps[0].repetitions[0] = 9;
  draft.steps.push({ name: "Nie wysłano", repetitions: [] });
  draft.note = "Nie wysłano";

  const accepted = { id: "fixture-draft", version: 6 };
  assert.equal(calls.length, 2);
  resolutions[1](200, accepted);
  resolutions[0](409, conflict);
  assert.deepEqual(await second, accepted);
  await rejected;
  assert.deepEqual(calls.map(({ path, init }) => [path, init.method, JSON.parse(init.body)]), [
    [path, "PUT", { expected_version: 4, record: { steps: [{ name: "Próba A", repetitions: [0] }], note: "" } }],
    [path, "PUT", { expected_version: 5, record: { steps: [{ name: "Próba B", repetitions: [0, 2] }], note: "Szkic B" } }],
  ]);
});
