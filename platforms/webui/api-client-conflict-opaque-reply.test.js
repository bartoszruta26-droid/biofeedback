const assert = require('node:assert/strict');
const { test } = require('node:test');
const { createApiClient, ApiError } = require('./api-client.js');

for (const [body, label] of [
  ['', 'API request failed'],
  ['nonsensowna odpowiedź testowa', 'API returned invalid JSON']
]) {
  test('conflict remains HTTP 409 with ' + (body ? 'an unreadable' : 'an empty') + ' body', async () => {
    const requests = [];
    const fixture = {revision:4, title:'Fikcyjny wynik'};
    const api = createApiClient({fetchImpl: async (path, options) => {
      const method = options.method ?? 'GET';
      requests.push([path, method]);
      if (method === 'PUT') return {ok:false, status:409, text:async()=>body};
      return {ok:true, status:200, text:async()=>JSON.stringify(fixture)};
    }});
    const path = '/api/v1/game-results/synthetic';
    await assert.rejects(api.updateResource('game-results', 'synthetic', 3, {title:'Szkic'}), error => {
      assert.ok(error instanceof ApiError);
      assert.equal(error.status,409);
      assert.equal(error.message,label);
      assert.equal(error.payload,null);
      return true;
    });
    assert.deepEqual(requests,[[path,'PUT']]);
    assert.deepEqual(await api.getResource('game-results','synthetic'),fixture);
    assert.deepEqual(requests,[[path,'PUT'],[path,'GET']]);
  });
}
