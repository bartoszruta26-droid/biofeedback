"use strict";
const test = require("node:test");
const assert = require("node:assert/strict");
const vm = require("node:vm");
const fs = require("node:fs");
const path = require("node:path");
const source = fs.readFileSync(path.join(__dirname, "app.js"), "utf8");

function element() {
  const handlers = {};
  const classes = new Set();
  return {
    children: [], textContent: "", value: "", hidden: false, disabled: false, dataset: {},
    classList: {
      add: (value) => classes.add(value),
      remove: (value) => classes.delete(value),
      toggle: (value, force) => {
        if (force ?? !classes.has(value)) classes.add(value); else classes.delete(value);
      },
      contains: (value) => classes.has(value)
    },
    addEventListener: (type, cb) => { handlers[type] = cb; },
    fire: (type) => handlers[type]?.({ preventDefault() {} }),
    replaceChildren(...children) { this.children = children; this.value = ""; },
    append(...children) { this.children.push(...children); },
    add(child) { this.children.push(child); },
    reset() { this.value = ""; }
  };
}
const items = (items = []) => ({ items });
const tick = () => new Promise(resolve => setImmediate(resolve));
function deferred() {
  let resolve;
  const promise = new Promise(done => { resolve = done; });
  return { promise, resolve };
}
function harness(overrides = {}) {
  const elements = new Map();
  const byId = (id) => {
    if (!elements.has(id)) elements.set(id, element());
    return elements.get(id);
  };
  byId("appShell").hidden = true;
  const api = {
    login: async () => ({}), getCurrentUser: async () => ({ username: "test", role: "administrator" }),
    logout: async () => ({}), getStatus: async () => ({ status: "ready", shared_data_ready: true }),
    getPatients: async () => items(), listResources: async () => items(),
    getTrainingSessions: async () => items(), getTrainingResults: async () => items(),
    getGameSessions: async () => items(), getGameResults: async () => items(), ...overrides
  };
  vm.runInNewContext(source, {
    document: { getElementById: byId, querySelectorAll: () => [], documentElement: element(),
      createElement: element, addEventListener() {} },
    window: { BiofeedbackApi: { createApiClient: () => api }, addEventListener() {},
      location: { hash: "" }, localStorage: { getItem() {}, setItem() {} } },
    Option: function(text, value) { this.textContent = text; this.value = value; }
  });
  return byId;
}
function texts(node) { return [node.textContent, ...node.children.flatMap(texts)].join(" "); }

test("partial collection failure does not hide successful independent results", async () => {
  const get = harness({
    getTrainingSessions: async () => items([{id:"session-ok"}]),
    getTrainingResults: async () => { throw Error("offline"); },
    getGameSessions: async () => items([{id:"game-ok"}]),
    getGameResults: async () => items([{id:"result-ok"}])
  });
  await get("loginForm").fire("submit");
  await tick();
  assert.match(texts(get("trainingSessions")), /session-ok/);
  assert.match(texts(get("trainingResults")), /Nie można odświeżyć/);
  assert.match(texts(get("gameSessions")), /game-ok/);
  assert.match(texts(get("gameResults")), /result-ok/);
  assert.match(get("trainingMessage").textContent, /wyniki treningowe/);
});

test("logout clears views immediately and discards late reads from old session", async () => {
  const patients = deferred(), measurements = deferred(), training = deferred(), logout = deferred();
  const get = harness({
    getPatients: () => patients.promise,
    listResources: () => measurements.promise,
    getTrainingSessions: () => training.promise,
    logout: () => logout.promise
  });
  await get("loginForm").fire("submit");
  const pendingLogout = get("logoutButton").fire("click");
  assert.equal(get("appShell").hidden, true);
  assert.equal(get("loginButton").disabled, true);
  patients.resolve(items([{id:"old-patient", firstName:"Old"}]));
  measurements.resolve(items([{id:"old-measurement"}]));
  training.resolve(items([{id:"old-training"}]));
  await tick();
  for (const id of ["patientRecords","measurementRecords","trainingSessions","gameSessions","gameResults"])
    assert.equal(get(id).children.length, 0, id);
  assert.equal(get("trainingPatient").children.length, 1);
  logout.resolve({});
  await pendingLogout;
  assert.equal(get("loginButton").disabled, false);
  assert.equal(get("currentUser").textContent, "");
});

test("unready shared storage is not shown as healthy", async () => {
  const get = harness({ getStatus: async () => ({status:"degraded",shared_data_ready:false}) });
  await tick();
  assert.equal(get("apiStatus").classList.contains("status-ok"), false);
  assert.match(get("apiSummary").textContent, /niedostępny/);
});
