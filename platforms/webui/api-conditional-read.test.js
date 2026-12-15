"use strict";

const assert = require("node:assert/strict");
const { test } = require("node:test");
const { ApiError, createApiClient } = require("./api-client.js");

test("a bodyless 304 is not a successful empty collection or a cache hit", async () => {
  const calls = [];
  const replies = [
    {ok:false,status:304,text:async()=>""},
    {ok:true,status:200,text:async()=>JSON.stringify({items:[]})},
    {ok:true,status:200,text:async()=>JSON.stringify({items:[{id:"fixture",score:0}]})},
  ];
  const api = createApiClient({
    fetchImpl: async (url,init) => {
      calls.push([url,init.method ?? "GET"]);
      return replies.shift();
    },
  });
  await assert.rejects(api.listResources("training-results"), error =>
    error instanceof ApiError && error.status === 304 && error.payload === null);
  assert.deepEqual(calls,[["/api/v1/training-results","GET"]],
    "a 304 response must not trigger an implicit repeat");
  assert.deepEqual(await api.listResources("training-results"), {items:[]});
  assert.deepEqual(await api.listResources("training-results"), {items:[{id:"fixture",score:0}]});
  assert.equal(calls.length,3);
});
