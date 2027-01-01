"use strict";

const test = require("node:test");
const assert = require("node:assert/strict");
const { createApiClient, ApiError } = require("./api-client.js");

test("HTTP request joins a configured prefix with exactly one boundary slash", async () => {
  const cases = [
    ["", "/api/v1/status"],
    ["/", "/api/v1/status"],
    ["/tools/biofeedback///", "/tools/biofeedback/api/v1/status"],
    ["https://fixture.invalid/tools/biofeedback//", "https://fixture.invalid/tools/biofeedback/api/v1/status"]
  ];
  for (const [baseUrl, expected] of cases) {
    const calls = [];
    const api = createApiClient({
      baseUrl,
      fetchImpl: async (url) => {
        calls.push(url);
        return response(200, { ready: true });
      }
    });
    assert.deepEqual(await api.getStatus(), { ready: true });
    assert.deepEqual(calls, [expected]);
  }
});

function response(status, payload) {
  return {
    ok: status >= 200 && status < 300,
    status,
    text: async () => payload === undefined ? "" : JSON.stringify(payload)
  };
}

test("a synchronous transport failure cancels its deadline and allows a fresh read", async () => {
  const source = require("node:fs").readFileSync(require.resolve("./api-client.js"), "utf8");
  const pending = new Map(), signals = [];
  const sandbox = {
    module: { exports: {} },
    AbortController,
    setTimeout(callback) {
      const handle = Symbol("deadline");
      pending.set(handle, callback);
      return handle;
    },
    clearTimeout(handle) { pending.delete(handle); }
  };
  require("node:vm").runInNewContext(source, sandbox);
  const { ApiError, createApiClient } = sandbox.module.exports;
  const api = createApiClient({
    fetchImpl(_url, init) {
      signals.push(init.signal);
      if (signals.length === 1) throw Error("synthetic transport startup failure");
      return Promise.resolve(response(200, { ready: true }));
    },
  });
  await assert.rejects(api.getStatus(), error => error instanceof ApiError &&
    error.status === 0 && error.code === undefined && error.message === "API is unavailable");
  assert.equal(pending.size, 0, "failed transport must not leave a deadline");
  assert.equal(signals[0].aborted, false);
  assert.equal((await api.getStatus()).ready, true);
  assert.equal(pending.size, 0);
  assert.equal(signals.length, 2);
  assert.notEqual(signals[0], signals[1]);
});

test("status and device endpoints use the v1 API contract", async () => {
  const calls = [];
  const api = createApiClient({
    fetchImpl: async (url, init) => {
      calls.push({ url, init });
      return response(200, { ok: true });
    }
  });
  assert.deepEqual(await api.getStatus(), { ok: true });
  assert.deepEqual(await api.getDevices(), { ok: true });
  assert.equal(calls[0].url, "/api/v1/status");
  assert.equal(calls[1].url, "/api/v1/devices");
});

test("cancelling a read does not cancel an independent pending write", async () => {
  const caller = new AbortController();
  const calls = [];
  let finishWrite;
  const api = createApiClient({
    fetchImpl: (url, init) => {
      const method = init.method ?? "GET";
      calls.push({ url, method, signal: init.signal });
      return new Promise((resolve, reject) => {
        init.signal.addEventListener("abort", () =>
          reject(Object.assign(new Error("synthetic cancellation"), { name: "AbortError" })),
          { once: true });
        if (method === "POST") finishWrite = () => resolve(response(201, { id: "fixture-result" }));
      });
    }
  });
  const pendingRead = api.request("/api/v1/status", { signal: caller.signal });
  const readCheck = assert.rejects(pendingRead, (error) =>
    error instanceof ApiError && error.status === 0 && error.code !== "REQUEST_TIMEOUT");
  const pendingWrite = api.createTrainingResult({ fixtureLabel: "independent" });
  const both = Promise.all([readCheck, pendingWrite]);
  const settled = assert.doesNotReject(async () => {
    caller.abort();
    finishWrite();
    const [, result] = await both;
    assert.deepEqual(result, { id: "fixture-result" });
  });
  await settled;
  assert.notEqual(calls[0].signal, calls[1].signal);
  assert.equal(calls[0].signal.aborted, true);
  assert.equal(calls[1].signal.aborted, false);
  assert.deepEqual(calls.map(({ url, method }) => [url, method]), [
    ["/api/v1/status", "GET"],
    ["/api/v1/training-results", "POST"]
  ]);
});

test("a missing fetch transport fails before allocating a read deadline", async () => {
  const source = require("node:fs").readFileSync(require.resolve("./api-client.js"), "utf8");
  let deadlines = 0;
  const sandbox = {
    module: { exports: {} },
    AbortController,
    setTimeout() { deadlines++; return 1; },
    clearTimeout() {}
  };
  require("node:vm").runInNewContext(source, sandbox);
  const { createApiClient, ApiError } = sandbox.module.exports;
  const api = createApiClient({ fetchImpl: null });

  await assert.rejects(api.getStatus(), error =>
    error instanceof ApiError && error.status === 0 && error.code === undefined &&
    error.message === "Fetch API is unavailable");
  assert.equal(deadlines, 0);
});

test("a server error retains its HTTP status when reading the body fails", async () => {
  let requests = 0;
  const api = createApiClient({
    fetchImpl: async () => {
      requests += 1;
      if (requests > 1) return response(200, { ready: true });
      return { ok: false, status: 503, text: async () => { throw new TypeError("synthetic body read failure"); } };
    }
  });
  await assert.rejects(api.getStatus(), (error) => {
    assert.ok(error instanceof ApiError);
    assert.equal(error.status, 503);
    assert.equal(error.message, "API request failed");
    assert.equal(error.payload, null);
    return true;
  });
  assert.equal(requests, 1);
  assert.deepEqual(await api.getStatus(), { ready: true });
  assert.equal(requests, 2);
});

test("an aborted 503 body is not recast as a completed HTTP failure", async () => {
  const api = createApiClient({ fetchImpl: async () => ({
    ok: false,
    status: 503,
    text: async () => { throw Object.assign(new Error("synthetic cancellation"), { name: "AbortError" }); }
  }) });
  await assert.rejects(api.getStatus(), (error) => {
    assert.ok(error instanceof ApiError);
    assert.equal(error.status, 0);
    return true;
  });
});

test("device identifiers are URL encoded and commands are POST", async () => {
  let call;
  const api = createApiClient({
    fetchImpl: async (url, init) => {
      call = { url, init };
      return response(202, { accepted: true });
    }
  });
  await api.connectDevice("sensor / 1");
  assert.equal(call.url, "/api/v1/devices/sensor%20%2F%201/connect");
  assert.equal(call.init.method, "POST");
});

test("a timed-out status read does not abort a parallel successful read", { timeout: 2000 }, async () => {
  const requests = [];
  const api = createApiClient({
    requestTimeoutMs: 15,
    fetchImpl: async (url, { signal }) => {
      assert.equal(url, "/api/v1/status");
      requests.push(signal);
      if (requests.length === 1) {
        return new Promise((resolve, reject) => {
          signal.addEventListener("abort", () => {
            reject(Object.assign(new Error("synthetic slow response"), { name: "AbortError" }));
          }, { once: true });
        });
      }
      return response(200, { ready: true });
    }
  });

  const timeoutCheck = assert.rejects(api.getStatus(), error =>
    error instanceof ApiError && error.code === "REQUEST_TIMEOUT");
  const quickRead = api.getStatus();
  const [result] = await Promise.all([quickRead, timeoutCheck]);

  assert.deepEqual(result, { ready: true });
  assert.equal(requests.length, 2);
  assert.notEqual(requests[0], requests[1]);
  assert.equal(requests[0].aborted, true);
  assert.equal(requests[1].aborted, false);
});

for (const items of [[], [{ id: "demo-1" }]]) {
  test("a partial collection response cannot replace a complete list (" + items.length + " rows)", async () => {
    const calls = [];
    const client = createApiClient({ fetchImpl: async (url) => {
      calls.push(url);
      if (calls.length === 1) return new Response(JSON.stringify({ items }), {
        status: 206, headers: { "Content-Range": "bytes 0-5/100" }
      });
      return new Response(JSON.stringify({ items: [] }), { status: 200 });
    }});
    await assert.rejects(client.getTrainingResults(), {
      name: "ApiError", status: 206, payload: null,
      message: "API returned a partial resource list"
    });
    assert.equal(calls.length, 1, "partial list response must not trigger an automatic retry");
    assert.deepEqual(await client.getTrainingResults(), { items: [] });
    assert.deepEqual(calls, ["/api/v1/training-results", "/api/v1/training-results"]);
  });
}


test("the low-level request still allows an intentional partial technical read", async () => {
  const client = createApiClient({ fetchImpl: async (url, init) => {
    assert.equal(url, "/technical-fixture");
    assert.equal(init.headers.Range, "bytes=0-5");
    return new Response('{"demo":true}', { status: 206 });
  }});
  assert.deepEqual(await client.request("/technical-fixture", { headers: { Range: "bytes=0-5" } }), { demo: true });
});

test("HTTP errors preserve status and payload", async () => {
  const api = createApiClient({
    fetchImpl: async () => response(503, { message: "service unavailable" })
  });
  await assert.rejects(api.getStatus(), (error) => {
    assert.ok(error instanceof ApiError);
    assert.equal(error.status, 503);
    assert.equal(error.message, "service unavailable");
    return true;
  });
});

test("an HTML gateway failure retains its HTTP status without exposing the body", async () => {
  const api = createApiClient({
    fetchImpl: async () => ({
      ok: false, status: 502, text: async () => "<html>Synthetic gateway failure</html>"
    })
  });
  await assert.rejects(api.getStatus(), (error) => {
    assert.ok(error instanceof ApiError);
    assert.equal(error.status, 502);
    assert.equal(error.payload, null);
    assert.equal(error.message, "API request failed");
    return true;
  });
});

test("HTTP errors distinguish false-like JSON values from an absent payload", async () => {
  for (const payload of [false, 0, "", null, undefined]) {
    const api = createApiClient({ fetchImpl: async () => response(503, payload) });
    await assert.rejects(api.getStatus(), (error) => {
      assert.ok(error instanceof ApiError);
      assert.equal(error.status, 503);
      assert.equal(error.payload, payload ?? null);
      assert.equal(error.message, "API request failed");
      return true;
    });
  }
});

test("a successful JSON read preserves scalar values distinct from an empty response", async () => {
  const payloads = [false, 0, "", undefined];
  let calls = 0;
  const api = createApiClient({
    fetchImpl: async () => response(calls === 3 ? 204 : 200, payloads[calls++])
  });

  assert.equal(await api.getStatus(), false);
  assert.equal(await api.getStatus(), 0);
  assert.equal(await api.getStatus(), "");
  assert.equal(await api.getStatus(), null);
  assert.equal(calls, 4);
});

test("a successful 204 response needs no JSON body and does not affect the next read", async () => {
  const calls = [];
  const api = createApiClient({
    fetchImpl: async (url, init) => {
      calls.push([url, init.method ?? "GET"]);
      return calls.length === 1 ? response(204) : response(200, { ready: true });
    }
  });

  assert.equal(await api.deleteResource("training-sessions", "fixture-session", 1), null);
  assert.deepEqual(await api.getStatus(), { ready: true });
  assert.deepEqual(calls, [
    ["/api/v1/training-sessions/fixture-session", "DELETE"],
    ["/api/v1/status", "GET"]
  ]);
});

test("an absent body and a whitespace-only body are not equivalent on successful status reads", async () => {
  const bodies = ["", " \t\r\n", "{\"ready\":true}"];
  const requests = [];
  const api = createApiClient({ fetchImpl: async (url) => {
    const index = requests.push(url) - 1;
    assert.ok(index < bodies.length, "unexpected retry");
    return { ok: true, status: 200, text: async () => bodies[index] };
  } });
  assert.equal(await api.getStatus(), null);
  await assert.rejects(api.getStatus(), error => {
    assert.equal(error.status, 200);
    assert.equal(error.message, "API returned invalid JSON");
    return true;
  });
  assert.equal(requests.length, 2, "malformed data must not trigger a retry");
  assert.deepEqual(await api.getStatus(), { ready: true });
  assert.deepEqual(requests, Array(3).fill("/api/v1/status"));
});

test("validation details stay intact without retrying a rejected draft", async () => {
  const calls = [];
  const validation = {
    message: "Nie zapisano szkicu ćwiczenia",
    details: [{ field: "label", reason: "synthetic validation result" }],
  };
  const api = createApiClient({
    fetchImpl: async (url, init) => {
      calls.push([url, init.method]);
      return calls.length === 1 ? response(422, validation) : response(201, { saved: true });
    },
  });
  await assert.rejects(api.createResource("training-sessions", { label: "" }), error => {
    assert.ok(error instanceof ApiError);
    assert.equal(error.status, 422);
    assert.equal(error.message, validation.message);
    assert.deepEqual(error.payload, validation);
    return true;
  });
  assert.deepEqual(calls, [["/api/v1/training-sessions", "POST"]]);
  assert.deepEqual(await api.createResource("training-sessions", { label: "synthetic" }), { saved: true });
  assert.equal(calls.length, 2);
});

test("a malformed success envelope does not confirm or repeat an update", async () => {
  const calls = [];
  const api = createApiClient({
    fetchImpl: async (url, init) => {
      calls.push([url, init.method ?? "GET"]);
      if (url === "/api/v1/status") return response(200, { ready: true });
      return { ok: true, status: 200, text: async () => '{"saved":' };
    },
  });
  const result = await Promise.allSettled([
    api.updateResource("training-sessions", "fictional-update", 2, { label: "Fixture" }),
    api.getStatus(),
  ]);
  assert.equal(result[0].status, "rejected");
  assert.ok(result[0].reason instanceof ApiError);
  assert.equal(result[0].reason.message, "API returned invalid JSON");
  assert.equal(result[0].reason.status, 200);
  assert.deepEqual(result[1], { status: "fulfilled", value: { ready: true } });
  assert.deepEqual(calls, [
    ["/api/v1/training-sessions/fictional-update", "PUT"],
    ["/api/v1/status", "GET"],
  ]);
});

test("invalid JSON is reported as an API error", async () => {
  const api = createApiClient({
    fetchImpl: async () => ({ ok: true, status: 200, text: async () => "not-json" })
  });
  await assert.rejects(api.getStatus(), (error) => error instanceof ApiError && error.message === "API returned invalid JSON");
});

test("a successful write status with a broken receipt still needs a separate read", async () => {
  const calls = [];
  const receipt = { id: "synthetic-confirmed", fixtureLabel: "created" };
  const api = createApiClient({
    fetchImpl: async (url, init) => {
      calls.push([url, init.method || "GET"]);
      if (init.method === "POST") return {
        status: 201, ok: true, text: async () => '{"id":'
      };
      return response(200, { items: [receipt] });
    }
  });
  const url = "/api/v1/training-results";
  await assert.rejects(api.createTrainingResult({ fixtureLabel: "created" }), error => {
    assert.ok(error instanceof ApiError);
    assert.equal(error.status, 201);
    assert.equal(error.message, "API returned invalid JSON");
    assert.equal(error.payload, null);
    return true;
  });
  assert.deepEqual(calls, [[url, "POST"]]);
  assert.deepEqual(await api.getTrainingResults(), { items: [receipt] });
  assert.deepEqual(calls, [[url, "POST"], [url, "GET"]]);
});

test("malformed HTTP error messages use a generic label without losing their payload", async () => {
  for (const message of [{ reason: "synthetic" }, 17, " \t "]) {
    const payload = { message, category: "fixture" };
    const api = createApiClient({ fetchImpl: async () => response(422, payload) });
    await assert.rejects(api.getStatus(), (error) => {
      assert.ok(error instanceof ApiError);
      assert.equal(error.status, 422);
      assert.equal(error.message, "API request failed");
      assert.deepEqual(error.payload, payload);
      return true;
    });
  }
});

test("network failures are normalized without inventing a successful state", async () => {
  const api = createApiClient({
    fetchImpl: async () => { throw new Error("connection refused"); }
  });
  await assert.rejects(api.getStatus(), (error) => error instanceof ApiError && error.status === 0 && error.message === "API is unavailable");
});

test("a throttled read reports HTTP 429 and is not retried by the API client", async () => {
  const urls = [];
  const payload = { message: "Synthetic request limit", retry_after_seconds: 15 };
  const api = createApiClient({
    fetchImpl: async (url) => {
      urls.push(url);
      return urls.length === 1 ? response(429, payload) : response(200, { ready: true });
    }
  });

  await assert.rejects(api.getStatus(), (error) => {
    assert.ok(error instanceof ApiError);
    assert.equal(error.status, 429);
    assert.equal(error.message, payload.message);
    assert.deepEqual(error.payload, payload);
    return true;
  });
  assert.deepEqual(urls, ["/api/v1/status"]);

  // Simulate a deliberate later read; no real wait or network is needed.
  assert.deepEqual(await api.getStatus(), { ready: true });
  assert.deepEqual(urls, ["/api/v1/status", "/api/v1/status"]);
});

test("a failure to start WebSocket transport leaves HTTP reads working", async () => {
  const states = [];
  class FailingFixtureSocket {
    constructor() { throw new Error("synthetic transport start failure"); }
  }
  const api = createApiClient({
    WebSocketImpl: FailingFixtureSocket,
    fetchImpl: async () => response(200, { ready: true })
  });
  const subscription = api.subscribeEvents(() => assert.fail("no messages expected"), state => states.push(state));
  subscription.close();
  assert.equal(states.length, 1);
  assert.equal(states[0].state, "unavailable");
  assert.ok(states[0].error instanceof ApiError);
  assert.equal(states[0].error.message, "WebSocket could not be started");
  assert.deepEqual(await api.getStatus(), { ready: true });
});

test("measurement WebSocket uses secure transport on HTTPS origins", () => {
  let socketUrl;
  class FakeWebSocket {
    constructor(value) { socketUrl = value; this.listeners = {}; }
    addEventListener(name, callback) { this.listeners[name] = callback; }
    close() {}
  }
  const api = createApiClient({
    baseUrl: "https://biofeedback.example",
    WebSocketImpl: FakeWebSocket
  });
  const subscription = api.subscribeMeasurements(() => {});
  assert.equal(socketUrl, "wss://biofeedback.example/ws/measurements");
  subscription.close();
});

test("overlapping status reads retain the status and body of their own response", { timeout: 1000 }, async () => {
  let releaseFirst;
  const firstResponse = new Promise((resolve) => { releaseFirst = resolve; });
  let calls = 0;
  const api = createApiClient({
    fetchImpl: async (url) => {
      assert.equal(url, "/api/v1/status");
      calls += 1;
      return calls === 1 ? firstResponse : response(200, { ready: true });
    }
  });

  const previous = api.getStatus();
  const rejected = assert.rejects(previous, (error) => {
    assert.ok(error instanceof ApiError);
    assert.equal(error.status, 503);
    assert.deepEqual(error.payload, { message: "synthetic service unavailable" });
    return true;
  });
  assert.deepEqual(await api.getStatus(), { ready: true });
  releaseFirst(response(503, { message: "synthetic service unavailable" }));
  await rejected;
  assert.equal(calls, 2);
});

test("login stores bearer token in memory and protected calls attach it", async () => {
  const calls = [];
  const api = createApiClient({
    fetchImpl: async (url, init) => {
      calls.push({ url, init });
      if (url === "/api/v1/auth/login") return response(200, { access_token: "a".repeat(64), token_type: "Bearer" });
      if (url === "/api/v1/auth/me") {
        return init.headers.Authorization
          ? response(200, { username: "operator", role: "clinician" })
          : response(401, { message: "authentication required" });
      }
      if (url === "/api/v1/auth/logout") return response(200, { ok: true });
      return response(404, { message: "not found" });
    }
  });

  await api.login("operator", "example-password");
  assert.equal(calls[0].init.headers.Authorization, undefined);
  assert.equal(calls[0].init.method, "POST");
  assert.deepEqual(await api.getCurrentUser(), { username: "operator", role: "clinician" });
  assert.equal(calls[1].init.headers.Authorization, "Bearer " + "a".repeat(64));
  await api.logout();
  assert.equal(calls[2].init.headers.Authorization, "Bearer " + "a".repeat(64));
  await assert.rejects(api.getCurrentUser(), (error) => error instanceof ApiError && error.status === 401);
  assert.equal(calls[3].init.headers.Authorization, undefined);
});

test("lost write response leaves the result unconfirmed until a separate read", async () => {
  const methods = [];
  const applied = { version: 3, label: "synthetic saved entry" };
  let current = { version: 2, label: "synthetic prior entry" };
  const api = createApiClient({
    fetchImpl: async (_url, init) => {
      const method = init.method ?? "GET";
      methods.push(method);
      if (method === "PUT") {
        current = applied;
        return {
          ok: true, status: 200,
          text: async () => { throw new Error("synthetic lost write response"); }
        };
      }
      return response(200, current);
    }
  });

  await assert.rejects(api.updateResource("training-sessions", "fixture", 2, { label: applied.label }), error => {
    assert.ok(error instanceof ApiError);
    assert.equal(error.status, 0, "the response body did not confirm the save");
    return true;
  });
  assert.deepEqual(methods, ["PUT"], "an uncertain write must not trigger a retry");
  assert.deepEqual(await api.getResource("training-sessions", "fixture"), applied);
  assert.deepEqual(methods, ["PUT", "GET"]);
});

test("a timed-out write response stays unconfirmed until an explicit read", { timeout: 1000 }, async () => {
  const source = require("node:fs").readFileSync(require.resolve("./api-client.js"), "utf8");
  const timers = new Map(), methods = [];
  const sandbox = {
    module: { exports: {} }, AbortController,
    setTimeout(callback) {
      const handle = Symbol("deadline");
      timers.set(handle, callback);
      return handle;
    },
    clearTimeout(handle) { timers.delete(handle); }
  };
  require("node:vm").runInNewContext(source, sandbox);
  let bodyStarted;
  const reading = new Promise(resolve => { bodyStarted = resolve; });
  let record = { version: 2 };
  const api = sandbox.module.exports.createApiClient({
    fetchImpl: async (_url, init) => {
      const method = init.method ?? "GET";
      methods.push(method);
      if (method !== "PUT") return response(200, record);
      record = { version: 3 };
      return { status: 200, ok: true, text: () => new Promise((_, reject) => {
        init.signal.addEventListener("abort", () =>
          reject(Object.assign(new Error("synthetic write body timeout"), { name: "AbortError" })), { once: true });
        bodyStarted();
      }) };
    }
  });
  const pending = api.updateResource("training-sessions", "fixture", 2, { label: "synthetic" });
  const expectedError = assert.rejects(pending, error =>
    error instanceof sandbox.module.exports.ApiError && error.status === 0 && error.code === "REQUEST_TIMEOUT");
  await reading;
  assert.equal(timers.size, 1);
  timers.values().next().value();
  await expectedError;
  assert.equal(timers.size, 0);
  assert.deepEqual(methods, ["PUT"], "no automatic write replay or follow-up read");
  assert.equal((await api.getResource("training-sessions", "fixture")).version, 3);
  assert.deepEqual(methods, ["PUT", "GET"]);
  assert.equal(timers.size, 0);
});

test("login rejects malformed bearer tokens", async () => {
  const api = createApiClient({ fetchImpl: async () => response(200, { access_token: "g".repeat(64) }) });
  await assert.rejects(api.login("operator", "example-password"), (error) =>
    error instanceof ApiError && error.message === "API login response did not contain an access token");
});

test("login rejects a successful response without an access token", async () => {
  const api = createApiClient({ fetchImpl: async () => response(200, { ok: true }) });
  await assert.rejects(api.login("operator", "example-password"), (error) =>
    error instanceof ApiError && error.message === "API login response did not contain an access token");
});


test("a body read failure is not readiness and a fresh status request still succeeds", async () => {
  let requests = 0;
  const api = createApiClient({
    fetchImpl: async () => {
      requests++;
      if (requests !== 1) return response(200, { ready: true });
      return {
        ok: true,
        status: 200,
        text: async () => { throw new Error("synthetic response body read failure"); }
      };
    }
  });

  await assert.rejects(api.getStatus(), (error) => {
    assert.ok(error instanceof ApiError);
    assert.equal(error.status, 0);
    assert.equal(error.code, undefined);
    assert.equal(error.payload.cause, "synthetic response body read failure");
    return true;
  });
  assert.deepEqual(await api.getStatus(), { ready: true });
  assert.equal(requests, 2);
});

test("invalid identifier types never become read or write targets", async () => {
  const calls = [];
  const api = createApiClient({ fetchImpl: async (url, init) => {
    calls.push([url, init.method || "GET"]);
    return response(200, { fixture: "ok" });
  } });
  const targets = [
    true, false, {}, [], ["synthetic"], 1.5, NaN, Infinity,
    Number.MAX_SAFE_INTEGER + 1, 23n, Symbol("synthetic")
  ];
  for (const id of targets) {
    for (const method of ["getResource", "updateResource", "deleteResource"]) {
      assert.throws(() => api[method]("training-sessions", id, 1, {}),
        error => error instanceof ApiError && error.status === 400 &&
          error.message === "Resource identifier must be text or a safe integer");
    }
  }
  assert.deepEqual(calls, []);
  await api.getResource("training-sessions", "0007");
  await api.updateResource("training-sessions", 7, 1, {});
  await api.deleteResource("training-sessions", "7", 2);
  assert.deepEqual(calls, [
    ["/api/v1/training-sessions/0007", "GET"],
    ["/api/v1/training-sessions/7", "PUT"],
    ["/api/v1/training-sessions/7", "DELETE"]
  ]);
});

test("shared resource CRUD methods use versioned collection routes", async () => {
  const calls = [];
  const api = createApiClient({
    fetchImpl: async (url, init) => {
      calls.push({ url, init });
      return response(200, { ok: true });
    }
  });

  await api.getPatients();
  await api.createPatient({ display_name: "Test" });
  await api.updatePatient("record id", 2, { display_name: "Changed" });
  await api.deletePatient("record id", 3);
  await api.createTrainingSession({ patient_id: "patient-1" });
  await api.createTrainingResult({ session_id: "training-1" });
  await api.createGameSession({ game_id: "pong" });
  await api.createGameResult({ game_id: "pong", score: 10 });

  assert.equal(calls[0].url, "/api/v1/patients");
  assert.equal(calls[1].url, "/api/v1/patients");
  assert.equal(calls[1].init.method, "POST");
  assert.equal(calls[2].url, "/api/v1/patients/record%20id");
  assert.equal(calls[2].init.method, "PUT");
  assert.deepEqual(JSON.parse(calls[2].init.body), {
    expected_version: 2, record: { display_name: "Changed" }
  });
  assert.equal(calls[3].init.method, "DELETE");
  assert.deepEqual(JSON.parse(calls[3].init.body), { expected_version: 3 });
  assert.equal(calls[4].url, "/api/v1/training-sessions");
  assert.equal(calls[5].url, "/api/v1/training-results");
  assert.equal(calls[6].url, "/api/v1/game-sessions");
  assert.equal(calls[7].url, "/api/v1/game-results");
});

test("a rejected synthetic update does not cancel an independent pending save", async () => {
  const calls = [];
  let releaseSave;
  const waiting = new Promise(resolve => { releaseSave = resolve; });
  const api = createApiClient({
    fetchImpl: async (url, init) => {
      calls.push({ url, method: init.method, signal: init.signal });
      if (init.method === "POST") return waiting;
      return response(422, { message: "Synthetic rejected update", details: ["fixture"] });
    }
  });
  const pending = api.createTrainingResult({ fixtureLabel: "independent" });
  try {
    await assert.rejects(api.updateResource("training-results", "fixture-other", 1, { fixtureLabel: "" }), error => {
      assert.ok(error instanceof ApiError);
      assert.equal(error.status, 422);
      assert.equal(error.message, "Synthetic rejected update");
      assert.deepEqual(error.payload.details, ["fixture"]);
      return true;
    });
    assert.deepEqual(calls.map(({ url, method }) => [url, method]), [
      ["/api/v1/training-results", "POST"],
      ["/api/v1/training-results/fixture-other", "PUT"]
    ]);
    assert.ok(calls[0].signal && calls[1].signal);
    assert.notEqual(calls[0].signal, calls[1].signal);
    assert.equal(calls[0].signal.aborted, false);
  } finally {
    releaseSave(response(201, { saved: "independent" }));
    await pending;
  }
  assert.deepEqual(await pending, { saved: "independent" });
  assert.equal(calls.length, 2);
});

test("an explicit zero resource identifier does not become a collection read", async () => {
  const paths = [];
  const api = createApiClient({
    fetchImpl: async (url) => {
      paths.push(url);
      return response(200, {});
    }
  });

  await api.getResource("training-results", 0);
  await api.getResource("training-results", "0");
  await api.listResources("training-results");

  assert.deepEqual(paths, [
    "/api/v1/training-results/0",
    "/api/v1/training-results/0",
    "/api/v1/training-results"
  ]);
});

test("resource client rejects unsupported collection names", async () => {
  const api = createApiClient({ fetchImpl: async () => response(200, {}) });
  assert.throws(() => api.listResources("../users"), (error) =>
    error instanceof ApiError && error.status === 400);
});

test("a caller cancellation reaches the transport without becoming a deadline error", async () => {
  const caller = new AbortController();
  const options = { signal: caller.signal };
  let transportSignal;
  const api = createApiClient({
    requestTimeoutMs: 200,
    fetchImpl: async (url, init) => {
      transportSignal = init.signal;
      return new Promise((resolve, reject) => {
        transportSignal.addEventListener("abort", () => {
          reject(Object.assign(new Error("synthetic cancellation"), { name: "AbortError" }));
        }, { once: true });
      });
    }
  });

  const pending = api.request("/api/v1/status", options);
  const check = assert.rejects(pending, (error) => {
    assert.ok(error instanceof ApiError);
    assert.equal(error.status, 0);
    return error.code !== "REQUEST_TIMEOUT";
  });
  caller.abort();
  await check;
  assert.equal(transportSignal.aborted, true);
  assert.equal(options.signal, caller.signal);

  const next = new AbortController();
  const recovered = createApiClient({
    fetchImpl: async (url, init) => {
      transportSignal = init.signal;
      return response(200, { ready: true });
    }
  });
  assert.deepEqual(await recovered.request("/api/v1/status", { signal: next.signal }), { ready: true });
  next.abort();
  assert.equal(transportSignal.aborted, false, "completion removes the caller's abort listener");
});

test("a completed read detaches only its own caller abort listener", async () => {
  const handlers = new Set(), pending = new Map();
  const signal = {
    aborted: false,
    addEventListener(type, handler) {
      assert.equal(type, "abort");
      handlers.add(handler);
    },
    removeEventListener(type, handler) {
      assert.equal(type, "abort");
      assert.equal(handlers.delete(handler), true);
    }
  };
  const api = createApiClient({
    fetchImpl: (url, init) => new Promise(resolve => pending.set(url, { resolve, signal: init.signal }))
  });

  const first = api.request("/api/v1/status?fixture=first", { signal });
  const second = api.request("/api/v1/status?fixture=second", { signal });
  const [a, b] = Array.from(pending.values());
  assert.equal(handlers.size, 2);

  a.resolve(response(200, { ready: true }));
  assert.deepEqual(await first, { ready: true });
  assert.equal(handlers.size, 1);
  handlers.forEach(handle => handle());
  assert.equal(a.signal.aborted, false);
  assert.equal(b.signal.aborted, true);

  const error = assert.rejects(second, { name: "ApiError", status: 200 });
  b.resolve({ ok: true, status: 200, text: async () => "not JSON" });
  await error;
  assert.equal(handlers.size, 0);
});

test("request deadline exposes a typed timeout distinct from an unrelated abort", async () => {
  const err = Object.assign(new Error("synthetic transport detail"), { name: "AbortError" });
  const unrelated = createApiClient({ fetchImpl: async () => { throw err; } });
  await assert.rejects(unrelated.getStatus(), error => {
    assert.equal(error.code, undefined);
    assert.equal(error.message, "API is unavailable");
    return true;
  });
  const timed = createApiClient({ requestTimeoutMs: 1, fetchImpl: async (url, init) =>
    new Promise((resolve, reject) => init.signal.addEventListener("abort", () => reject(err), { once: true }))
  });
  await assert.rejects(timed.getStatus(), error => {
    assert.equal(error.status, 0);
    assert.equal(error.code, "REQUEST_TIMEOUT");
    assert.equal(error.message, "API request timed out");
    return true;
  });
});


test("caller cancellation while reading a body leaves a concurrent body readable", { timeout: 1000 }, async () => {
  const caller = new AbortController();
  const signals = [];
  const release = [];
  let signalBodyReads;
  const bodiesReading = new Promise((resolve) => { signalBodyReads = resolve; });
  const api = createApiClient({
    fetchImpl: async (url, init) => {
      assert.equal(url, "/api/v1/status");
      signals.push(init.signal);
      return {
        ok: true,
        status: 200,
        text: () => new Promise((resolve, reject) => {
          release.push(resolve);
          init.signal.addEventListener("abort", () => {
            reject(Object.assign(new Error("synthetic body cancelled"), { name: "AbortError" }));
          }, { once: true });
          if (release.length === 2) signalBodyReads();
        })
      };
    }
  });

  const first = api.request("/api/v1/status", { signal: caller.signal });
  const second = api.getStatus();
  const outcomes = Promise.allSettled([first, second]);
  await bodiesReading;
  caller.abort();
  release[1](JSON.stringify({ ready: true }));
  const [cancelled, completed] = await outcomes;

  assert.equal(cancelled.status, "rejected");
  assert.ok(cancelled.reason instanceof ApiError);
  assert.equal(cancelled.reason.status, 0);
  assert.notEqual(cancelled.reason.code, "REQUEST_TIMEOUT");
  assert.deepEqual(completed, { status: "fulfilled", value: { ready: true } });
  assert.equal(signals.length, 2);
  assert.notEqual(signals[0], signals[1]);
  assert.equal(signals[0].aborted, true);
  assert.equal(signals[1].aborted, false);
});

test("request deadline covers the response body and a fresh read still succeeds", { timeout: 2000 }, async () => {
  const signals = [];
  const api = createApiClient({
    requestTimeoutMs: 10,
    fetchImpl: async (url, init) => {
      assert.equal(url, "/api/v1/status");
      signals.push(init.signal);
      if (signals.length === 1) {
        return {
          status: 200,
          ok: true,
          text: () => new Promise((resolve, reject) => {
            init.signal.addEventListener("abort", () => {
              reject(Object.assign(new Error("synthetic interrupted body"), { name: "AbortError" }));
            }, { once: true });
          })
        };
      }
      return response(200, { ready: true });
    }
  });
  await assert.rejects(api.getStatus(), (error) =>
    error instanceof ApiError && error.code === "REQUEST_TIMEOUT" && error.status === 0);
  assert.deepEqual(await api.getStatus(), { ready: true });
  assert.equal(signals.length, 2);
  assert.notEqual(signals[0], signals[1]);
  assert.equal(signals[0].aborted, true);
  assert.equal(signals[1].aborted, false);
});

test("a write whose 201 body times out is not replayed or mistaken for a confirmed save", { timeout: 2000 }, async () => {
  const fs = require("node:fs");
  const vm = require("node:vm");
  const source = fs.readFileSync(require.resolve("./api-client.js"), "utf8");
  const timers = new Map(), calls = [];
  let nextTimer = 0, finishRead;
  const sandbox = {
    module: { exports: {} },
    AbortController,
    setTimeout(callback) { timers.set(++nextTimer, callback); return nextTimer; },
    clearTimeout(id) { timers.delete(id); }
  };
  vm.runInNewContext(source, sandbox);
  const api = sandbox.module.exports.createApiClient({
    fetchImpl: async (url, init) => {
      calls.push({url, method: init.method || "GET", signal: init.signal});
      if (url === "/api/v1/status") {
        return {ok: true, status: 200, text: () => new Promise(resolve => { finishRead = resolve; })};
      }
      if (calls.filter(call => call.method === "POST").length > 1) {
        return response(201, {id: "unexpected-replay"});
      }
      return {ok: true, status: 201, text: () => new Promise((resolve, reject) => {
        init.signal.addEventListener("abort", () => {
          reject(Object.assign(new Error("synthetic interrupted write body"), {name: "AbortError"}));
        }, {once: true});
      })};
    }
  });
  const writing = api.createResource("training-results", {exercise_name: "Synthetic only"});
  const reading = api.getStatus();
  await new Promise(resolve => setImmediate(resolve));
  assert.deepEqual([...timers.keys()], [1, 2]);
  assert.deepEqual(calls.map(({url, method}) => [url, method]), [
    ["/api/v1/training-results", "POST"], ["/api/v1/status", "GET"]
  ]);
  assert.equal(typeof finishRead, "function");
  timers.get(1)();
  await assert.rejects(writing, error =>
    error instanceof sandbox.module.exports.ApiError && error.code === "REQUEST_TIMEOUT" && error.status === 0);
  assert.deepEqual([...timers.keys()], [2]);
  assert.equal(calls[0].signal.aborted, true);
  assert.equal(calls[1].signal.aborted, false);
  finishRead('{"ready":true}');
  assert.equal((await reading).ready, true);
  assert.equal(calls.length, 2, "the ambiguous POST must not be sent again");
  assert.equal(timers.size, 0);
});

test("closing a live WebSocket subscription twice closes its transport only once", () => {
  const callbacks = {};
  const states = [];
  let closeCalls = 0;
  class FixtureSocket {
    addEventListener(name, callback) { callbacks[name] = callback; }
    close() { closeCalls++; }
  }
  const api = createApiClient({ WebSocketImpl: FixtureSocket });
  const subscription = api.subscribeEvents(() => {}, state => states.push(state));

  subscription.close();
  subscription.close();
  assert.equal(closeCalls, 1);
  callbacks.close({ code: 1000 });
  subscription.close();
  assert.equal(closeCalls, 1);
  assert.deepEqual(states, [{ state: "disconnected", code: 1000 }]);
});

test("WebSocket separates invalid JSON from a local message handler error", () => {
  let receive;
  class FixtureSocket {
    addEventListener(name, callback) {
      if (name === "message") receive = callback;
    }
  }
  const api = createApiClient({ WebSocketImpl: FixtureSocket });
  const calls = [], states = [];
  const handlerError = new Error("synthetic renderer failure");
  api.subscribeEvents((payload) => {
    calls.push(payload);
    if (payload.label === "first") throw handlerError;
  }, (state) => states.push(state));

  receive({ data: "not JSON" });
  receive({ data: '{"label":"first"}' });
  receive({ data: '{"label":"second"}' });

  assert.deepEqual(calls, [{ label: "first" }, { label: "second" }]);
  assert.deepEqual(states.map(({ state }) => state), ["invalid-message", "handler-error"]);
  assert.equal(states[1].error, handlerError);
});


test("a previously cancelled read reaches transport aborted without poisoning a fresh read", async () => {
  const prior = new AbortController();
  const next = new AbortController();
  prior.abort();
  const seen = [];
  const api = createApiClient({ fetchImpl: async (url, init) => {
    seen.push([url, init.signal.aborted]);
    if (init.signal.aborted) {
      throw Object.assign(new Error("synthetic cancellation"), { name: "AbortError" });
    }
    return response(200, { ready: true });
  } });

  await assert.rejects(api.request("/api/v1/status?fixture=cancelled", { signal: prior.signal }), error => {
    assert.equal(error.status, 0);
    assert.equal(error.code, undefined);
    return true;
  });
  assert.deepEqual(await api.request("/api/v1/status?fixture=fresh", { signal: next.signal }), { ready: true });
  assert.deepEqual(seen, [
    ["/api/v1/status?fixture=cancelled", true],
    ["/api/v1/status?fixture=fresh", false]
  ]);
});

test("independent reads do not add default headers to caller-owned options", async () => {
  const headers = Object.freeze({ "X-Read-Label": "fixture" });
  const options = Object.freeze({ headers });
  const observed = [];
  const api = createApiClient({
    fetchImpl: async (url, init) => {
      observed.push({ url, headers: init.headers });
      return response(200, { ready: true });
    }
  });

  assert.deepEqual(await api.request("/api/v1/status", options), { ready: true });
  assert.deepEqual(await api.getStatus(), { ready: true });
  assert.deepEqual(observed, [
    { url: "/api/v1/status", headers: { Accept: "application/json", "X-Read-Label": "fixture" } },
    { url: "/api/v1/status", headers: { Accept: "application/json" } }
  ]);
  assert.notEqual(observed[0].headers, headers);
  assert.deepEqual(options, { headers: { "X-Read-Label": "fixture" } });
});

test("WebSocket reports a rejected async message handler without dropping the next event", async () => {
  let receive;
  class FixtureSocket {
    addEventListener(name, callback) {
      if (name === "message") receive = callback;
    }
  }
  const api = createApiClient({ WebSocketImpl: FixtureSocket });
  const calls = [], states = [];
  const handlerError = new Error("synthetic async handler failure");
  let rejectHandler;
  const outcome = new Promise((resolve, reject) => { rejectHandler = reject; });
  // Keep the red test deterministic; the client still needs to observe this rejection.
  outcome.catch(() => {});
  api.subscribeEvents((payload) => {
    calls.push(payload.label);
    if (payload.label === "first") return outcome;
  }, (state) => states.push(state));

  receive({ data: '{"label":"first"}' });
  assert.deepEqual(states, []);
  rejectHandler(handlerError);
  await new Promise(resolve => setImmediate(resolve));
  receive({ data: '{"label":"second"}' });

  assert.deepEqual(calls, ["first", "second"]);
  assert.deepEqual(states, [{ state: "handler-error", error: handlerError }]);
});

test("WebSocket stops delivering messages once the subscription closes", async (t) => {
  for (const localClose of [true, false]) {
    await t.test(localClose ? "local close requested" : "remote close received", () => {
      const callbacks = {};
      class FixtureSocket {
        addEventListener(name, callback) { callbacks[name] = callback; }
        close() {}
      }
      const api = createApiClient({ WebSocketImpl: FixtureSocket });
      const delivered = [], states = [];
      const subscription = api.subscribeEvents(payload => delivered.push(payload), state => states.push(state));

      callbacks.message({ data: '{"label":"active"}' });
      if (localClose) subscription.close();
      else callbacks.close({ code: 1000 });

      callbacks.message({ data: '{"label":"late"}' });
      callbacks.message({ data: "not JSON" });
      if (localClose) callbacks.close({ code: 1000 });

      assert.deepEqual(delivered, [{ label: "active" }]);
      assert.deepEqual(states, [{ state: "disconnected", code: 1000 }]);
    });
  }
});

test("WebSocket does not report a late handler failure after close", async (t) => {
  for (const localClose of [true, false]) {
    await t.test(localClose ? "local close requested" : "remote close received", async () => {
      const callbacks = {};
      class FixtureSocket {
        addEventListener(name, callback) { callbacks[name] = callback; }
        close() {}
      }

      const api = createApiClient({ WebSocketImpl: FixtureSocket });
      const states = [];
      let rejectHandler;
      const outcome = new Promise((resolve, reject) => { rejectHandler = reject; });
      const subscription = api.subscribeEvents(() => outcome, state => states.push(state));

      callbacks.message({ data: '{"label":"synthetic"}' });
      if (localClose) subscription.close();
      else callbacks.close({ code: 1000 });
      rejectHandler(new Error("synthetic stale callback"));
      await new Promise(resolve => setImmediate(resolve));
      if (localClose) callbacks.close({ code: 1000 });

      assert.deepEqual(states, [{ state: "disconnected", code: 1000 }]);
    });
  }
});

test("HTTP reads preserve a configured mount path with or without a final slash", async () => {
  for (const baseUrl of ["https://service.example.test/demo", "https://service.example.test/demo/"]) {
    const urls = [];
    const api = createApiClient({
      baseUrl,
      fetchImpl: async (url) => {
        urls.push(url);
        return response(200, { ok: true });
      }
    });
    assert.deepEqual(await api.getStatus(), { ok: true });
    assert.deepEqual(urls, ["https://service.example.test/demo/api/v1/status"]);
  }
});

test("closed event subscriptions ignore stale connection and transport status", async (t) => {
  for (const localClose of [true, false]) {
    await t.test(localClose ? "local close requested" : "remote close received", () => {
      const callbacks = {};
      class FixtureSocket {
        addEventListener(name, callback) { callbacks[name] = callback; }
        close() {}
      }
      const api = createApiClient({ WebSocketImpl: FixtureSocket });
      const states = [];
      const subscription = api.subscribeEvents(() => {}, ({ state }) => states.push(state));
      callbacks.open();
      callbacks.error();
      if (localClose) subscription.close();
      else callbacks.close({ code: 1000 });
      callbacks.open();
      callbacks.error();
      if (localClose) callbacks.close({ code: 1000 });
      assert.deepEqual(states, ["connected", "error", "disconnected"]);
    });
  }
});


test("versioned updates preserve explicitly supplied false-like record fields", async () => {
  const calls = [];
  const api = createApiClient({
    fetchImpl: async (url, init) => {
      calls.push({ url, init });
      return response(200, {});
    }
  });
  const record = { fixtureCount: 0, fixtureEnabled: false, fixtureLabel: "" };
  await api.updateResource("training-results", "fixture-record", 2, record);
  assert.equal(calls.length, 1);
  assert.equal(calls[0].url, "/api/v1/training-results/fixture-record");
  assert.equal(calls[0].init.method, "PUT");
  assert.deepEqual(JSON.parse(calls[0].init.body), { expected_version: 2, record });
});

test("the read deadline stays set until a successful response body is consumed", async () => {
  const fs = require("node:fs");
  const vm = require("node:vm");
  const source = fs.readFileSync(require.resolve("./api-client.js"), "utf8");
  const pending = new Map();
  const cleared = [];
  let finish, seenSignal;
  const sandbox = {
    module: { exports: {} },
    AbortController,
    setTimeout(callback) {
      pending.set(1, callback);
      return 1;
    },
    clearTimeout(id) {
      cleared.push(id);
      pending.delete(id);
    }
  };
  vm.runInNewContext(source, sandbox);
  const api = sandbox.module.exports.createApiClient({
    fetchImpl: async (url, init) => {
      seenSignal = init.signal;
      return {
        ok: true, status: 200,
        text: () => new Promise(resolve => { finish = resolve; })
      };
    }
  });
  const result = api.getStatus();
  await new Promise(resolve => setImmediate(resolve));
  assert.equal(pending.size, 1, "deadline must cover the unread body");
  assert.equal(seenSignal.aborted, false);
  finish('{"status":"ready"}');
  assert.equal((await result).status, "ready");
  assert.deepEqual(cleared, [1], "completed read must clear its own deadline once");
  assert.equal(pending.size, 0);
  assert.equal(seenSignal.aborted, false);
});

test("an unserializable draft never reaches the transport", async () => {
  const calls = [];
  const api = createApiClient({
    fetchImpl: async (url, init) => {
      calls.push([url, init.method, JSON.parse(init.body)]);
      return response(201, { saved: true });
    },
  });
  const draft = { label: "synthetic draft" };
  draft.loop = draft;
  assert.throws(() => api.createResource("training-sessions", draft), TypeError);
  assert.deepEqual(calls, [], "serialization failure must not send an empty write");

  const valid = { label: "independent synthetic draft" };
  assert.deepEqual(await api.createResource("training-sessions", valid), { saved: true });
  assert.deepEqual(calls, [["/api/v1/training-sessions", "POST", valid]]);
});

test("a status read still works when AbortController is not available", async () => {
  const source = require("node:fs").readFileSync(require.resolve("./api-client.js"), "utf8");
  const sandbox = {
    module: { exports: {} },
    setTimeout() { assert.fail("no deadline without AbortController"); },
    clearTimeout() { assert.fail("no deadline handle to clear"); }
  };
  require("node:vm").runInNewContext(source, sandbox);
  const { createApiClient } = sandbox.module.exports;
  const calls = [];
  const api = createApiClient({
    fetchImpl: async (url, init) => {
      assert.equal(init.signal, undefined);
      calls.push(url);
      return response(200, { ready: true });
    },
  });

  assert.equal((await api.getStatus()).ready, true);
  assert.deepEqual(calls, ["/api/v1/status"]);
});

test("independent concurrent updates keep their own revisions and outcomes", { timeout: 1000 }, async () => {
  const calls = [];
  const pending = new Map();
  const api = createApiClient({
    fetchImpl: (url, init) => new Promise(resolve => {
      calls.push([url, init.method, JSON.parse(init.body)]);
      pending.set(url, resolve);
    }),
  });
  const slow = "/api/v1/training-sessions/fixture-a";
  const fast = "/api/v1/training-sessions/fixture-b";
  const conflict = { message: "synthetic conflict", current_version: 4 };
  const existing = api.updateResource("training-sessions", "fixture-a", 3, { label: "Draft A" });
  const failed = assert.rejects(existing, error => {
    assert.ok(error instanceof ApiError);
    assert.equal(error.status, 409);
    assert.deepEqual(error.payload, conflict);
    return true;
  });
  const other = api.updateResource("training-sessions", "fixture-b", 7, { label: "Draft B" });
  pending.get(fast)(response(200, { id: "fixture-b", version: 8 }));
  assert.deepEqual(await other, { id: "fixture-b", version: 8 });
  pending.get(slow)(response(409, conflict));
  await failed;
  assert.deepEqual(calls, [
    [slow, "PUT", { expected_version: 3, record: { label: "Draft A" } }],
    [fast, "PUT", { expected_version: 7, record: { label: "Draft B" } }],
  ]);
});

test("a caller can still cancel a read without a client-side AbortController", async () => {
  const source = require("node:fs").readFileSync(require.resolve("./api-client.js"), "utf8");
  const sandbox = {
    module: { exports: {} },
    setTimeout() { assert.fail("no deadline without AbortController"); },
    clearTimeout() { assert.fail("no deadline handle to clear"); }
  };
  require("node:vm").runInNewContext(source, sandbox);
  const { createApiClient, ApiError } = sandbox.module.exports;
  // The host transport can supply a signal even when the adapter cannot create one.
  const caller = new AbortController();
  const signals = [];
  const api = createApiClient({
    fetchImpl: async (url, init) => {
      assert.equal(url, "/api/v1/status");
      signals.push(init.signal);
      if (signals.length > 1) return response(200, { ready: true });
      assert.equal(init.signal, caller.signal);
      return new Promise((resolve, reject) => {
        init.signal.addEventListener("abort", () =>
          reject(Object.assign(new Error("synthetic transport abort"), { name: "AbortError" })),
          { once: true });
      });
    }
  });
  const result = api.request("/api/v1/status", { signal: caller.signal });
  const cancelled = assert.rejects(result, (error) => {
    assert.ok(error instanceof ApiError);
    assert.equal(error.status, 0);
    assert.equal(error.code, undefined);
    assert.equal(error.payload.cause, "synthetic transport abort");
    return true;
  });
  caller.abort();
  await cancelled;
  assert.equal((await api.getStatus()).ready, true);
  assert.deepEqual(signals, [caller.signal, undefined]);
});

test("a stale training session write reports conflict without retrying or blocking a fresh read", async () => {
  const endpoint = "/api/v1/training-sessions/fixture";
  const conflict = { message: "synthetic version conflict", current_version: 3 };
  const current = { version: 3, label: "existing synthetic entry" };
  const calls = [];
  const api = createApiClient({
    fetchImpl: async (url, init) => {
      calls.push({ url, method: init.method ?? "GET", body: init.body });
      return init.method === "PUT" ? response(409, conflict) : response(200, current);
    }
  });

  await assert.rejects(api.updateResource("training-sessions", "fixture", 2, { label: "draft" }), (error) => {
    assert.ok(error instanceof ApiError);
    assert.equal(error.status, 409);
    assert.deepEqual(error.payload, conflict);
    return true;
  });
  assert.equal(calls.length, 1, "a rejected write must not be retried automatically");
  assert.deepEqual(await api.getResource("training-sessions", "fixture"), current);
  assert.deepEqual(calls.map(({ url, method }) => [url, method]), [[endpoint, "PUT"], [endpoint, "GET"]]);
  assert.deepEqual(JSON.parse(calls[0].body), { expected_version: 2, record: { label: "draft" } });
});

test("an unavailable WebSocket reports once without disabling HTTP status reads", async () => {
  const states = [];
  const messages = [];
  const calls = [];
  const api = createApiClient({
    WebSocketImpl: null,
    fetchImpl: async (url) => {
      calls.push(url);
      return response(200, { ready: true });
    }
  });

  const subscription = api.subscribeMeasurements((message) => messages.push(message),
    (state) => states.push(state));
  subscription.close();
  subscription.close();

  assert.deepEqual(states.map(({ state }) => state), ["unavailable"]);
  assert.ok(states[0].error instanceof ApiError);
  assert.equal(states[0].error.message, "WebSocket is unavailable");
  assert.deepEqual(messages, []);
  assert.deepEqual(await api.getStatus(), { ready: true });
  assert.deepEqual(calls, ["/api/v1/status"]);
});

test("response parsing failures cancel the request deadline without a late abort", async () => {
  const source = require("node:fs").readFileSync(require.resolve("./api-client.js"), "utf8");
  const pending = new Map();
  const sandbox = {
    module: { exports: {} },
    AbortController,
    setTimeout(callback) {
      const handle = Symbol("deadline");
      pending.set(handle, callback);
      return handle;
    },
    clearTimeout(handle) { pending.delete(handle); }
  };
  require("node:vm").runInNewContext(source, sandbox);
  const { createApiClient, ApiError } = sandbox.module.exports;

  for (const failure of ["malformed", "unreadable"]) {
    let signal;
    const api = createApiClient({
      fetchImpl: async (url, init) => {
        signal = init.signal;
        assert.equal(pending.size, 1);
        return {
          ok: true, status: 200,
          text: async () => {
            if (failure === "unreadable") throw new Error("synthetic body read error");
            return "broken JSON";
          }
        };
      }
    });
    const expected = failure === "unreadable" ? "API is unavailable" : "API returned invalid JSON";
    await assert.rejects(api.getStatus(), error => error instanceof ApiError &&
      error.message === expected && error.code === undefined);
    assert.equal(pending.size, 0, "response failure must cancel its deadline");
    assert.equal(signal.aborted, false);
  }
});

test("version zero stays explicit in synthetic update and delete requests", async () => {
  const calls = [];
  const api = createApiClient({
    fetchImpl: async (url, init) => {
      calls.push({ url, method: init.method, body: JSON.parse(init.body) });
      return response(200, {});
    }
  });
  const url = "/api/v1/training-results/synthetic-version-zero";
  const record = { fixtureLabel: "versioned draft" };
  await api.updateResource("training-results", "synthetic-version-zero", 0, record);
  await api.deleteResource("training-results", "synthetic-version-zero", 0);
  assert.deepEqual(calls, [
    { url, method: "PUT", body: { expected_version: 0, record } },
    { url, method: "DELETE", body: { expected_version: 0 } }
  ]);
});


test("a 429 during a write preserves the rate-limit details without replaying the POST", async () => {
  const calls = [];
  const limited = {message: "Synthetic rate limit", retry_after_seconds: 15};
  const data = {exercise_name: "Synthetic result", completed_repetitions: 0};
  const api = createApiClient({
    fetchImpl: async (url, init) => {
      calls.push([url, init.method ?? "GET", init.body ? JSON.parse(init.body) : null]);
      if (calls.length === 1) return response(429, limited);
      return response(200, {ready: true});
    }
  });
  await assert.rejects(api.createResource("training-results", data), error => {
    assert.ok(error instanceof ApiError);
    assert.equal(error.status, 429);
    assert.deepEqual(error.payload, limited);
    return true;
  });
  const write = ["/api/v1/training-results", "POST", data];
  assert.deepEqual(calls, [write]);
  assert.deepEqual(await api.getStatus(), {ready: true});
  assert.deepEqual(calls, [write, ["/api/v1/status", "GET", null]]);
});

test("a rate-limited update or deletion is not replayed", async () => {
  const limited = {message: "Synthetic rate limit", retry_after_seconds: 15};
  const record = {label: "Synthetic update"};
  for (const [method, write, body] of [
    ["PUT", api => api.updateResource("training-sessions", "fixture", 2, record),
      {expected_version: 2, record}],
    ["DELETE", api => api.deleteResource("training-sessions", "fixture", 2),
      {expected_version: 2}]
  ]) {
    const calls = [];
    const api = createApiClient({
      fetchImpl: async (url, init) => {
        calls.push([url, init.method ?? "GET", init.body ? JSON.parse(init.body) : null]);
        if (calls.length === 1) return response(429, limited);
        return response(200, {ready: true});
      }
    });
    await assert.rejects(write(api), error => error instanceof ApiError &&
      error.status === 429 && error.payload.retry_after_seconds === 15);
    const expected = ["/api/v1/training-sessions/fixture", method, body];
    assert.deepEqual(calls, [expected]);
    assert.deepEqual(await api.getStatus(), {ready: true});
    assert.deepEqual(calls, [expected, ["/api/v1/status", "GET", null]]);
  }
});

for (const status of [409, 412]) {
  test(`an unreadable HTTP ${status} receipt still reports a write conflict without retrying`, async () => {
    const calls = [];
    const conflict = new Response(new ReadableStream({
      start(stream) { stream.error(new TypeError("synthetic response interrupted")); },
    }), { status });
    const api = createApiClient({ fetchImpl: async (url, init) => {
      calls.push([url, init.method ?? "GET"]);
      return init.method === "PUT" ? conflict : response(200, { version: 3 });
    }});
    const write = api.updateResource("game-results", "fixture", 2, { label: "draft" });
    await assert.rejects(write, error => error instanceof ApiError &&
      error.status === status && error.payload === null && error.code === undefined);
    assert.deepEqual(await api.getResource("game-results", "fixture"), { version: 3 });
    assert.deepEqual(calls, [
      ["/api/v1/game-results/fixture", "PUT"],
      ["/api/v1/game-results/fixture", "GET"],
    ]);
  });
}

test("caller cancellation while reading a conflict remains cancellation", async () => {
  const caller = new AbortController();
  let start;
  const reading = new Promise(resolve => { start = resolve; });
  const api = createApiClient({ fetchImpl: async (_url, init) => ({
    ok: false, status: 409,
    text: () => new Promise((_, reject) => {
      init.signal.addEventListener("abort", () =>
        reject(new DOMException("synthetic cancellation", "AbortError")), { once: true });
      start();
    }),
  }) });
  const result = assert.rejects(api.request("/fixture", { method: "PUT", signal: caller.signal }),
    error => error instanceof ApiError && error.status === 0 && error.code !== "REQUEST_TIMEOUT");
  await reading;
  caller.abort();
  await result;
});

for (const phase of ["headers", "body"]) {
  test(`a write receipt delivered after its deadline cannot confirm a save (${phase})`, { timeout: 2000 }, async () => {
    const calls = [];
    let aborts = 0;
    const client = createApiClient({
      requestTimeoutMs: 20,
      fetchImpl: async (url, init) => {
        calls.push([url, init.method]);
        const body = '{"id":"demo","version":2}';
        if (init.method !== "PUT") return new Response('{"ready":true}');
        // Simulate an adapter that notices AbortSignal but still fulfills.
        const late = new Promise((resolve) => init.signal.addEventListener("abort", () => {
          aborts += 1;
          resolve(body);
        }, { once: true }));
        if (phase === "headers") return new Response(await late, { status: 200 });
        return { status: 200, ok: true, text: () => late };
      }
    });

    await assert.rejects(client.updatePatient("demo", 1, { label: "Fixture" }), {
      name: "ApiError", status: 0, code: "REQUEST_TIMEOUT"
    }, phase);
    assert.deepEqual(await client.getStatus(), { ready: true });
    assert.equal(aborts, 1, phase);
    assert.deepEqual(calls, [["/api/v1/patients/demo", "PUT"], ["/api/v1/status", undefined]], phase);
  });
}

// CI invokes this entry point explicitly; include the branch's two standalone regressions.
require("./api-client-parse-failure-isolation.test.js");
require("./api-client.same-route-write-race.test.js");
