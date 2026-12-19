/* SPDX-License-Identifier: MIT */
"use strict";

const assert = require("node:assert/strict");
const test = require("node:test");
const {ApiError, createApiClient} = require("./api-client.js");

function brokenResponse(status) {
  const body = new ReadableStream({
    start(stream) { stream.error(new TypeError("synthetic upstream body cut short")); }
  });
  return new Response(body, {status});
}

test("a broken gateway body preserves the known 503 and does not replay a write", async () => {
  const calls = [];
  const api = createApiClient({fetchImpl: async (url, request) => {
    calls.push([url, request.method ?? "GET"]);
    if (request.method === "POST") return brokenResponse(503);
    return new Response("[]", {status: 200});
  }});
  const write = api.createResource("game-results", {label: "synthetic fixture"});
  const receipt = assert.rejects(write, error =>
    error instanceof ApiError && error.status === 503 &&
    error.message === "API request failed" && error.payload === null);
  assert.deepEqual(await api.listResources("game-results"), []);
  await receipt;
  assert.deepEqual(calls, [["/api/v1/game-results", "POST"], ["/api/v1/game-results", "GET"]]);
});

test("an interrupted success body still cannot confirm the write", async () => {
  const api = createApiClient({fetchImpl: async () => brokenResponse(201)});
  await assert.rejects(api.createResource("game-results", {label: "synthetic fixture"}),
    error => error instanceof ApiError && error.status === 0);
});

test("caller cancellation during a gateway body is still an abort, not a 503", async () => {
  const caller = new AbortController();
  let start;
  const started = new Promise(resolve => { start = resolve; });
  const api = createApiClient({fetchImpl: async (_url, request) => ({
    ok: false, status: 503,
    text: () => new Promise((_, reject) => {
      request.signal.addEventListener("abort", () => {
        reject(new DOMException("synthetic cancellation", "AbortError"));
      }, {once: true});
      start();
    })
  })});
  const receipt = assert.rejects(api.request("/fixture", {signal: caller.signal}),
    error => error instanceof ApiError && error.status === 0 &&
      error.code !== "REQUEST_TIMEOUT");
  await started;
  caller.abort();
  await receipt;
});
