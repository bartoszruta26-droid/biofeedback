/* SPDX-License-Identifier: MIT */
const assert = require('node:assert/strict');
const {test} = require('node:test');
const {createApiClient} = require('./api-client.js');

test('versioned write and separate read preserve nested array order and duplicates', async () => {
  const sent = {fixtureSections: [{labels: ['beta', 'alfa', 'beta']}, {labels: []}]};
  const calls = [];
  let stored;
  const api = createApiClient({fetchImpl: async (_url, options) => {
    const method = options.method ?? 'GET';
    calls.push(method);
    if (method === 'PUT') {
      const wire = JSON.parse(options.body);
      assert.equal(wire.expected_version, 4);
      assert.deepEqual(wire.record, sent);
      stored = wire.record;
    }
    assert.ok(stored, 'fixture must be written before being read');
    return {ok: true, status: 200, text: async () => JSON.stringify(stored)};
  }});
  const written = await api.updateResource('game-results', 'fixture', 4, sent);
  assert.deepEqual(written, sent);
  assert.deepEqual(calls, ['PUT']);
  written.fixtureSections[0].labels.reverse().push('local-only');
  assert.deepEqual(await api.getResource('game-results', 'fixture'), sent);
  assert.deepEqual(calls, ['PUT', 'GET']);
});
