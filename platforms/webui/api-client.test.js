"use strict";

const test = require("node:test");
const assert = require("node:assert/strict");
const { createApiClient, ApiError } = require("./api-client.js");

function response(status, payload) {
  return {
    ok: status >= 200 && status < 300,
    status,
    text: async () => payload === undefined ? "" : JSON.stringify(payload)
  };
}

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

test("invalid JSON is reported as an API error", async () => {
  const api = createApiClient({
    fetchImpl: async () => ({ ok: true, status: 200, text: async () => "not-json" })
  });
  await assert.rejects(api.getStatus(), (error) => error instanceof ApiError && error.message === "API returned invalid JSON");
});

test("network failures are normalized without inventing a successful state", async () => {
  const api = createApiClient({
    fetchImpl: async () => { throw new Error("connection refused"); }
  });
  await assert.rejects(api.getStatus(), (error) => error instanceof ApiError && error.status === 0 && error.message === "API is unavailable");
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

test("resource client rejects unsupported collection names", async () => {
  const api = createApiClient({ fetchImpl: async () => response(200, {}) });
  assert.throws(() => api.listResources("../users"), (error) =>
    error instanceof ApiError && error.status === 400);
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
