/* SPDX-License-Identifier: MIT */
const assert = require("node:assert/strict");
const test = require("node:test");
const {createApiClient, ApiError} = require("./api-client.js");

test("a stopped response body cannot confirm a write even after HTTP 201", async () => {
  const calls = [];
  const draft = Object.freeze({title:"Synthetic row", note:""});
  const confirmed = {id:"fixture-row", version:2, record:draft};
  const api = createApiClient({fetchImpl: async (url, options) => {
    const method = options.method || "GET";
    calls.push({url, method, body:options.body});
    if (method === "POST") return {
      ok:true, status:201, text:async () => { throw Error("synthetic response interrupted"); }
    };
    return {ok:true, status:200, text:async () => JSON.stringify(confirmed)};
  }});
  await assert.rejects(api.createResource("training-sessions",draft), e =>
    e instanceof ApiError && e.status === 0 && e.code === undefined &&
    e.payload.cause === "synthetic response interrupted");
  assert.deepEqual(calls, [{url:"/api/v1/training-sessions",method:"POST",body:JSON.stringify(draft)}]);
  assert.deepEqual(await api.getResource("training-sessions","fixture-row"), confirmed);
  assert.deepEqual(calls.map(x=>[x.method,x.url]), [
    ["POST","/api/v1/training-sessions"], ["GET","/api/v1/training-sessions/fixture-row"]
  ]);
});
