const assert = require("node:assert/strict");
const test = require("node:test");
const { createApiClient } = require("./api-client.js");

function deferred() {
  let reject;
  const promise = new Promise((_, no) => { reject = no; });
  return { promise, reject };
}

for (const closeLocally of [true, false]) {
  test("stopping one subscription leaves the other active (" +
       (closeLocally ? "local close" : "remote close") + ")", async () => {
    const sockets = new Map(), states = { events: [], measurements: [] };
    const seen = [], closedFailure = deferred(), liveFailure = deferred();
    class FixtureSocket {
      constructor(url) {
        this.events = new Map();
        this.closeCalls = 0;
        sockets.set(new URL(url).pathname, this);
      }
      addEventListener(name, fn) { this.events.set(name, fn); }
      emit(name, event) { this.events.get(name)?.(event); }
      close() { this.closeCalls++; }
    }
    const api = createApiClient({ WebSocketImpl: FixtureSocket, baseUrl: "https://fixture.invalid" });
    const signal = api.subscribeMeasurements(() => closedFailure.promise, s => states.measurements.push(s));
    api.subscribeEvents(payload => {
      seen.push(payload.label);
      if (payload.label === "first synthetic event") return liveFailure.promise;
    }, s => states.events.push(s));
    const socketA = sockets.get("/ws/measurements"), socketB = sockets.get("/ws/events");
    socketA.emit("open");
    socketB.emit("open");
    socketA.emit("message", { data: '{"label":"discarded fixture"}' });
    socketB.emit("message", { data: '{"label":"first synthetic event"}' });

    if (closeLocally) signal.close();
    else socketA.emit("close", { code: 1000 });
    closedFailure.reject(new Error("closed synthetic handler"));
    liveFailure.reject(new Error("live synthetic handler"));
    await new Promise(resolve => setImmediate(resolve));
    if (closeLocally) socketA.emit("close", { code: 1000 });
    socketB.emit("message", { data: '{"label":"second synthetic event"}' });

    assert.equal(socketA.closeCalls, closeLocally ? 1 : 0);
    assert.equal(socketB.closeCalls, 0);
    assert.deepEqual(states.measurements, [{ state: "connected" }, { state: "disconnected", code: 1000 }]);
    assert.deepEqual(states.events.map(s => [s.state, s.error?.message]), [
      ["connected", undefined], ["handler-error", "live synthetic handler"]
    ]);
    assert.deepEqual(seen, ["first synthetic event", "second synthetic event"]);
  });
}
