"use strict";

const assert = require("node:assert/strict");
const fs = require("node:fs");
const test = require("node:test");
const vm = require("node:vm");

const source = fs.readFileSync(require.resolve("./app.js"), "utf8");
const trainingIds = ["trainingSessions", "trainingResults", "gameSessions", "gameResults"];
const extract = signature => {
  const start = source.indexOf(signature);
  const end = source.indexOf("\n  }", start);
  assert.ok(start >= 0 && end > start, signature);
  return source.slice(start, end + 4);
};
const tick = () => new Promise(resolve => setImmediate(resolve));

function fixture() {
  const nodes = new Map(), pending = new Map(), messages = new Map();
  function node(id) {
    if (!nodes.has(id)) nodes.set(id, new Map());
    const attributes = nodes.get(id);
    return {
      setAttribute: (name, value) => attributes.set(name, value),
      removeAttribute: name => attributes.delete(name),
    };
  }
  const load = id => new Promise((resolve, reject) => pending.set(id, {resolve, reject}));
  const api = {
    listResources(collection) {
      assert.equal(collection, "measurements");
      return load("measurementRecords");
    },
    getTrainingSessions: () => load("trainingSessions"),
    getTrainingResults: () => load("trainingResults"),
    getGameSessions: () => load("gameSessions"),
    getGameResults: () => load("gameResults"),
  };
  const entry = vm.runInNewContext([
    "let measurementRefreshId = 0, trainingRefreshId = 0, measurementHistoryRows;",
    "const trainingHistoryRows = new Map();",
    extract("function setRefreshPending("), extract("async function refreshMeasurements("),
    extract("async function refreshTraining("), "({refreshMeasurements, refreshTraining});"
  ].join("\n"), {
    api, document: {getElementById: node},
    discardMeasurementHistory() {}, discardTrainingHistory() {},
    renderMeasurementHistory() {}, renderTrainingHistory() {},
    setCollectionStatus() {}, setMessage(id, text) {messages.set(id, text);},
    markMeasurementsUnavailable() {messages.set("measurementMessage", "fixture unavailable");}
  });
  return {...entry, messages, pending, attr: (id, name) => nodes.get(id)?.get(name)};
}

test("settling all training lists does not clear a pending measurement announcement", async () => {
  const view = fixture();
  const measurement = view.refreshMeasurements();
  const training = view.refreshTraining();
  assert.equal(view.attr("measurementRecords", "aria-busy"), "true");
  for (const id of trainingIds) assert.equal(view.attr(id, "aria-busy"), "true");

  view.pending.get("gameResults").reject(Error("fixture unavailable"));
  await tick();
  assert.equal(view.attr("gameResults", "aria-busy"), "false");
  assert.equal(view.attr("trainingResults", "aria-busy"), "true");
  assert.equal(view.attr("refreshTraining", "aria-disabled"), "true");
  for (const id of trainingIds.slice(0, -1)) view.pending.get(id).resolve({items: []});
  assert.equal(await training, false);
  assert.equal(view.attr("refreshTraining", "aria-disabled"), undefined);
  assert.equal(view.attr("refreshMeasurements", "aria-disabled"), "true");
  assert.equal(view.attr("measurementRecords", "aria-busy"), "true");
  assert.match(view.messages.get("trainingMessage"), /Pobrane listy: 3\/4/);

  view.pending.get("measurementRecords").resolve({items: []});
  await measurement;
  assert.equal(view.attr("measurementRecords", "aria-busy"), "false");
  assert.equal(view.attr("refreshMeasurements", "aria-disabled"), undefined);
});

test("a failed measurement refresh leaves all independent training announcements pending", async () => {
  const view = fixture();
  const training = view.refreshTraining();
  const measurement = view.refreshMeasurements();
  view.pending.get("measurementRecords").reject(Error("fixture unavailable"));
  await measurement;
  assert.equal(view.attr("measurementRecords", "aria-busy"), "false");
  assert.equal(view.attr("refreshMeasurements", "aria-disabled"), undefined);
  assert.equal(view.messages.get("measurementMessage"), "fixture unavailable");
  for (const id of trainingIds) assert.equal(view.attr(id, "aria-busy"), "true");
  assert.equal(view.attr("refreshTraining", "aria-disabled"), "true");

  for (const id of trainingIds) view.pending.get(id).resolve({items: []});
  assert.equal(await training, true);
  for (const id of trainingIds) assert.equal(view.attr(id, "aria-busy"), "false");
  assert.equal(view.attr("refreshTraining", "aria-disabled"), undefined);
});

test("older training responses cannot clear busy markers from a newer refresh", async () => {
  const view = fixture();
  const first = view.refreshTraining();
  const older = new Map(view.pending);
  const measurement = view.refreshMeasurements();
  const second = view.refreshTraining();

  older.get("trainingSessions").resolve({items: []});
  older.get("trainingResults").reject(Error("obsolete result"));
  await tick();
  for (const id of trainingIds) assert.equal(view.attr(id, "aria-busy"), "true");
  assert.equal(view.messages.get("trainingMessage"), "Odświeżanie historii…");

  view.pending.get("gameResults").resolve({items: []});
  await tick();
  assert.equal(view.attr("gameResults", "aria-busy"), "false");
  assert.equal(view.attr("trainingResults", "aria-busy"), "true");
  older.get("gameSessions").resolve({items: []});
  older.get("gameResults").reject(Error("obsolete result"));
  await first;
  assert.equal(view.attr("refreshTraining", "aria-disabled"), "true");
  assert.equal(view.attr("measurementRecords", "aria-busy"), "true");
  assert.match(view.messages.get("trainingMessage"), /Sprawdzono listy: 1\/4. Niepobrane: 0/);

  for (const id of trainingIds.slice(0, -1)) view.pending.get(id).resolve({items: []});
  assert.equal(await second, true);
  for (const id of trainingIds) assert.equal(view.attr(id, "aria-busy"), "false");
  assert.equal(view.attr("refreshTraining", "aria-disabled"), undefined);
  assert.equal(view.attr("measurementRecords", "aria-busy"), "true");

  view.pending.get("measurementRecords").resolve({items: []});
  await measurement;
  assert.equal(view.attr("measurementRecords", "aria-busy"), "false");
});
